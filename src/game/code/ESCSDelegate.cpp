//
// ESCSDelegate.cpp -- the original unit that holds ESCSDelegate, as one file.
//
// It was two files (this one and FearCSDelegate.cpp) until the data layout showed one original unit: its data starts at
// (the version number, the "es3a" and "V 001.000r" words, the twelve-id vehicle table, the two delegate cells,
// then the string pool in the order the functions use it), and the functions of both files interleave by address.  The
// first function of the unit is formatVersionString; getClass comes from IMPLEMENT_PERSISTENT.
// The match settings block belongs to another unit and is defined at the head of PlayerManager.cpp.
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include <ssCampaignSquadState.h>
#include "netGhostManager.h"
#include "FearPlayerPSC.h"
#include <ssConnectRequest.h>
#include <ssPlayerJoin.h>
#include <ssConnectAccept.h>
#include <ssActionCoordinator.h>
#include <ssTeamBalance.h>
#include <ssTeamRelation.h>
#include <ssCpuPreferences.h>
#include <ssMissionBriefState.h>
#include <ssMissionLifecycle.h>
#include <ssPlayerRep.h>
#include <ssVehicleDefClasses.h>
#include <datPlugin.h>
#include "simGame.h"
#include <ssVehicleClass.h>
#include <joinDelegate.h>
#include <time.h>          // stable build: the ban list's wall clock
#include <limits.h>        // stable build: LONG_MAX for the ban file's expiry
#line 33

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
SSComponent *findRegistryEntryByKey( Int32 key );

// The roster's saveGameLoaded byte gates the waiting room.

enum {
   SS_CSD_IDGUI_WAIT_ROOM = IDGUI_WAIT_ROOM,
   SS_CSD_IDGUI_DEBRIEF = IDGUI_DEBRIEF,
   SS_CSD_IDGUI_TRAINING = IDGUI_TRAINING
};

const BYTE gPingVerifyByte = 0xf0;

namespace SimGui {
extern Control *findControl(const char *name);
};


void forceRenderSingleFrame();


#if STARSIEGE_VERSION >= 1004
Int32 g_ssVersionNumber = 4;
#else
Int32 g_ssVersionNumber = 3;
#endif
const char ssGameTag[] = "es3a";
extern const char ssGameVersion[];
extern const char ssGameVersion[] = "V 001.000r";


// The accept applies the reply's limits through clamping helpers the original function inlines: each use
// copies its by-value parameter to a fresh stack temporary.
static inline Int32 acceptClampInt( Int32 value, Int32 fallback )
{
   return value > 0 ? value : fallback;
}

Int32 g_ssClientVehicleBlacklist[ 12 ] = { 27, 28, 29, 40, 42, 43, 44, 45, 133, 134, 137, 138 };
Int32 g_ssClientVehicleBlacklistCount = 12;
ESCSDelegate *gClientCSDelegate = NULL;
ESCSDelegate *gServerCSDelegate = NULL;

IMPLEMENT_PERSISTENT(ESCSDelegate);


//---------------------------------------------------------------------------------------------
// The timed string table, (count) / (array).  Eight-byte entries { owned name,
// expiry time }; the server's ban list as the original game keeps it.  Entries are added by the kick / ban
// console commands.  The entry type is ESCSDelegate.h's SSTimedString.
SSTimedStringList gSsTimedStrings;
void addTimedString(const char *name, float expiry);
Vehicle *loadClientVehicleBlob(UInt32 size, void *blob);   // stable build: PlayerManager.cpp, a blob is kept only when it holds a Vehicle
#line 88

extern "C" Int32 ssVehicleAdmissible( Int32 in_id, Int32 *out_reason, const char **out_which );   // ssVehicleDefs.cpp
extern "C" Int32 ssWeaponTypeKey( Int32 index );                                                 // ssWeaponDefs.cpp
extern "C" bool *ssWeaponTypeAllowedByte( Int32 index );                                        // ssWeaponDefs.cpp



// The four rule flags are set as the team mask is (setAllowedTeamMask, ssTeamBalance.h): through a by-value inline, the argument
// copied first.  onConnectionAccepted shows each copy: a 1-byte home made after the read's byte, stored
// from AL and reloaded into DL for the global.
static inline void setTeamsEnabled( bool enabled )        { gServerSettings.teamsEnabled = enabled; }
static inline void setDropInAllowed( bool allowed )       { gServerSettings.dropInAllowed = allowed; }
static inline void setAllowMixedTech( bool allowed )      { gServerSettings.allowMixedTech = allowed; }
static inline void setVehicleReserialise( bool factory )  { gServerSettings.vehicleReserialise = factory; }

// A flag the server wrote as a whole byte (buildConnectPacket's `reply.write( UInt8( .. ) )`), handed back by value:
// StreamIO::read( bool * )'s body with the result returned, so the caller's flag is not address-taken and keeps a register.
static inline bool readByteFlag( StreamIO &stream )
{
   UInt8 sb = 0;
   stream.read( sizeof( sb ), &sb );
   return sb != 0;
}

//=============================================================================================================================
// THE server-INFO query.  A client's ping (PingInfoQuery) is answered from getPingInfo, its follow-up game-info query
// (GameInfoQuery) from getGameInfo; the answers come back through gotPingInfo and gotGameInfo, which hand the answering
// server's record to the Join screen's delegate (manager id 0x281), the table's rows.  Wire format: the class tag "es3a",
// the version "V 001.000r", then the fields in the order writeServerInfoResponse packs them.
//=============================================================================================================================

extern Int32 g_ssVersionNumber;


void expireTimedStringEntries(float now);
bool lookupNamedCodeNoCase(const char *name, float *expiry);
extern const char *g_ssVersionFormat;

static inline char *timedStringCopy(const char *s)
{
   if(!s)
      return 0;
   return strcpy(new char[ strlen(s) + 1 ], s);
}

void formatVersionString( char *buf );

static inline void versionVar( void )
{
   const char *v = Console->getVariable( "Version" );
   if( v == NULL || *v == 0 )
   {
      char buf[ 12 ];
      formatVersionString( buf );
      Console->setVariable( "Version", buf );
   }
}

void formatVersionString( char *buf )
{
   char tmp[100];

   strcpy( buf, ssGameVersion );
   sprintf( tmp, "%02d", g_ssVersionNumber );

   buf[7]  = tmp[0];
   buf[8]  = tmp[1];
   buf[10] = 0;
}

// 46 bytes.  m_qsort's comparator for the three permission runs: second minus first.
//@WRITTEN 0x0045dc0c compareIntsDescending
int __cdecl compareIntsDescending( const void *first, const void *second )
{
   SSPermissionEntry a = *(const SSPermissionEntry *) first;
   SSPermissionEntry b = *(const SSPermissionEntry *) second;
   return b.id - a.id;
}

// The parent's argument handling decides: on failure the Dlg::Error text is set and the delegate
// stays unregistered; on success the delegate's PlayerManager joins the manager.
//@WRITTEN 0x0045dc3c ESCSDelegate::processArguments
bool ESCSDelegate::processArguments(int argc, const char **argv)
{
   if(Parent::processArguments(argc, argv))
   {
      playerManager = new PlayerManager;
      manager->addObject(playerManager);
      return true;
   }
   Console->setVariable("Dlg::Error", SimTagDictionary::getString(manager, IDSTR_INVALID_SERVER_PORT));
   return false;
}

// ---- stable build: bans that hold ----------------------------------------------------------------------------
// $Server::banByPort (default false): true matches a ban on the whole transport address 'IP:a.b.c.d:port' as stock
// did; false matches it on the address without the port, since a client's source port changes when it restarts.
// $Server::banPersist (default true): bans are kept in banlist.txt in the game folder, one line per ban,
// "<expiry, wall clock seconds since 1970> <address>", and their expiry runs on the wall clock, so a ban outlives a
// server restart and a mission change; false is stock: memory only, expiry on the server's sim time.
// Both are read when the ban list is first used; banPersist is latched then (the clock must not change under it).
// To lift a ban early: stop the server, take the line out of banlist.txt, start the server.
static int   gBanPersist   = -1;      // -1 not yet read
static long  gBanClockBase = 0;       // wall clock second the ban clock counts from (keeps the float expiry exact)
static const char *gBanFileName = "banlist.txt";

static void banLoad();

static bool banPersistOn(SimManager *manager)
{
   if(gBanPersist < 0)
   {
      gBanPersist = Console->getBoolVariable("$Server::banPersist", true) ? 1 : 0;
      gBanClockBase = long(time(NULL));
      if(gBanPersist)
         banLoad();
   }
   return gBanPersist != 0;
}

static float banClockNow(SimManager *manager)
{
   if(!banPersistOn(manager))
      return manager->getCurrentTime();
   return float(long(time(NULL)) - gBanClockBase);
}

// Copies the address without its port for an 'IP:a.b.c.d:port' address; any other address whole.  Bounded.
static void banHostPart(const char *address, char *out, int outSize)
{
   strncpy(out, address ? address : "", outSize - 1);
   out[outSize - 1] = 0;
   if(!strnicmp(out, "IP:", 3))
   {
      char *colon = strrchr(out + 3, ':');
      if(colon)
         *colon = 0;
   }
}

static bool banAddressMatch(const char *banned, const char *address)
{
   if(Console->getBoolVariable("$Server::banByPort", false))
      return !stricmp(banned, address);
   char a[128], b[128];
   banHostPart(banned, a, sizeof(a));
   banHostPart(address, b, sizeof(b));
   return !stricmp(a, b);
}

static bool banLookup(const char *address, float *expiry)
{
   for(int i = 0; i < gSsTimedStrings.size(); i++)
      if(banAddressMatch(gSsTimedStrings[i].name, address))
      {
         *expiry = gSsTimedStrings[i].expiry;
         return true;
      }
   return false;
}

// expireTimedStringEntries that says whether it removed anything (so the file is written only then).
static bool banExpire(float now)
{
   int before = gSsTimedStrings.size();
   expireTimedStringEntries(now);
   return gSsTimedStrings.size() != before;
}

static void banSave(SimManager *manager)
{
   if(!banPersistOn(manager))
      return;
   FILE *file = fopen(gBanFileName, "w");
   if(!file)
   {
      Console->printf("Ban: cannot write %s", gBanFileName);
      return;
   }
   long nowWall = long(time(NULL));
   float now = banClockNow(manager);
   for(int i = 0; i < gSsTimedStrings.size(); i++)
   {
      // stable build: the integer wall-clock expiry is written as it was read or set; the float ban clock rounds
      // an expiry months away to several seconds, which drifted on every load and save.
      long expiryWall = gSsTimedStrings[i].expiryWall;
      if(!expiryWall)
         expiryWall = nowWall + long(gSsTimedStrings[i].expiry - now);
      fprintf(file, "%ld %.127s\n", expiryWall, gSsTimedStrings[i].name);
   }
   fclose(file);
}

// Adds a ban on the wall clock: the float ban clock for the stock checks, the exact integer for the file.
static void banAddWall(const char *address, long expiryWall)
{
   addTimedString(address, float(expiryWall - gBanClockBase));
   gSsTimedStrings[gSsTimedStrings.size() - 1].expiryWall = expiryWall;
}

// Reads the leading expiry of a banlist.txt line: optional spaces and sign, then digits.  Returns the characters
// used (0: no number); a value that does not fit a 32-bit long is clamped to the long range (sscanf's %ld gives an
// undefined value for such a number).
static int banReadExpiry(const char *line, long *value)
{
   const char *p = line;
   while(*p == ' ' || *p == '\t')
      p++;
   bool negative = false;
   if(*p == '-' || *p == '+')
      negative = *p++ == '-';
   if(*p < '0' || *p > '9')
      return 0;
   double v = 0;
   while(*p >= '0' && *p <= '9')
      v = v * 10.0 + (*p++ - '0');
   if(negative)
      v = -v;
   *value = v > double(LONG_MAX) ? LONG_MAX : v < double(LONG_MIN) ? LONG_MIN : long(v);
   return int(p - line);
}

// Reads banlist.txt with bounded lines; a damaged file (a line too long, no number, no address) is ignored whole
// with a log line, and the bans read before it are dropped again.
static void banLoad()
{
   FILE *file = fopen(gBanFileName, "r");
   if(!file)
      return;
   int first = gSsTimedStrings.size();
   long nowWall = long(time(NULL));
   char line[256];
   int lineNo = 0;
   bool damaged = false;
   while(fgets(line, sizeof(line), file))
   {
      lineNo++;
      int len = strlen(line);
      if(len == sizeof(line) - 1 && line[len - 1] != '\n' && !feof(file))
      {
         damaged = true;
         break;
      }
      while(len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
         line[--len] = 0;
      if(!len)
         continue;
      long expiryWall;
      char address[128];
      int used = banReadExpiry(line, &expiryWall);
      if(!used || sscanf(line + used, "%127s", address) != 1)
      {
         damaged = true;
         break;
      }
      if(expiryWall <= nowWall)
         continue;
      // an expiry past the 32-bit clock (a hand-written "permanent" ban) is kept, at the latest second the file's
      // clock holds (January 2038)
      banAddWall(address, expiryWall);
   }
   fclose(file);
   if(damaged)
   {
      for(int i = gSsTimedStrings.size() - 1; i >= first; i--)
      {
         delete[] gSsTimedStrings[i].name;
         gSsTimedStrings.erase(i);
      }
      Console->printf("Ban: %s damaged at line %d, ignored", gBanFileName, lineNo);
      return;
   }
}
// ---- end of the bans ------------------------------------------------------------------------------------------

#line 182
//@WRITTEN 0x0045dca4 buildConnectRejectReason
void ESCSDelegate::onConnectionRequested(DNet::VC *vc, BYTE *data, int datalen)
{
   const char *reason = NULL;
   if(!isServer)
      reason = SimTagDictionary::getString(manager, IDSTR_CN_ERR_CONNECT_TO_CLIENT);
   if(!reason)
   {
      float expiry;
      // stable build: the ban list is matched by banLookup (by address without the port unless
      // $Server::banByPort; loaded from banlist.txt once unless $Server::banPersist is false).
      float now = banClockNow(manager);
      if(banExpire(now))
         banSave(manager);
      if(banLookup(vc->getAddressString() ? vc->getAddressString() : "", &expiry))
#line 193
      {
         char message[256];
         int minutes = int((expiry - now) / 60);
         sprintf(message, "You have been banned from this server for %d minutes.", minutes + 1);
         reason = stringTable.insert(message, false);
      }
   }

   // stable build: bounded read.  BitStream::readString writes up to 255 characters and a NUL, so every string
   // of the request is read into 256 bytes and then cut to the old 22 characters where the old code cut it; a
   // request that fitted the old 24 bytes reads and compares exactly as before.
   char buf[256];
#line 202
   buf[22] = 0;
   BitStream stream(data, datalen);
   if(!reason)
   {
      stream.read(4, buf);
      buf[4] = 0;
      if(strcmp(buf, ssGameTag))
         reason = SimTagDictionary::getString(manager, IDSTR_CN_ERR_FAILED_VALIDATION);
   }
   if(!reason)
   {
      stream.readString(buf);
      if(strcmp(buf, ssGameVersion))
         reason = SimTagDictionary::getString(manager, IDSTR_CN_ERR_BAD_VERSION);
   }
   if(!reason && playerManager->playerReps.size() >= gServerSettings.maxPlayers)
      reason = SimTagDictionary::getString(manager, IDSTR_CN_ERR_SERVER_FULL);
   if(!reason)
   {
      const char *password = Console->getVariable("$server::Password");
      stream.readString(buf);
      if(vc->getAddressString() && strnicmp(vc->getAddressString(), "COM", 3) && *password && strcmp(password, buf))
         reason = "Invalid Password";
   }
   if(!gServerSettings.dropInAllowed && playerManager->missionStarted)
      reason = SimTagDictionary::getString(manager, IDSTR_SERVER_NO_DROP_ERROR);

   UInt32 blobLen = 0;
   void *blob = NULL;
   if(!reason)
   {
      if(stream.readFlag())
      {
         blobLen = stream.readInt(8);
         blob = new char[blobLen];
         stream.read(blobLen, blob);
         // stable build: the blob must hold a Vehicle (a static_cast took any class the blob named, and the spawn
         // used it as a Vehicle); anything else is treated like a blob that does not load.
         Vehicle *vehicle = loadClientVehicleBlob(blobLen, blob);
#line 239
         if(!vehicle)
         {
            blobLen = 0;
            delete[] blob;
            blob = NULL;
         }
         else
            delete vehicle;
      }
      else
      {
         blobLen = 0;
         blob = NULL;
      }
   }

   BYTE numVehicles, numWeapons, numComponents;
   if(!reason)
   {
      stream.read(&numVehicles);
      if(numVehicles != gSsVehicleDefinitions.size())
         reason = SimTagDictionary::getString(IDSTR_CN_ERR_BAD_NUM_VEHICLES);
   }
   if(!reason)
   {
      stream.read(&numWeapons);
      if(numWeapons != gSsWeaponTypes.size())
         reason = SimTagDictionary::getString(IDSTR_CN_ERR_BAD_NUM_WEAPONS);
   }
   if(!reason)
   {
      stream.read(&numComponents);
      if(numComponents != g_ssComponentEntries.size())
         reason = SimTagDictionary::getString(IDSTR_CN_ERR_BAD_NUM_COMPONENTS);
   }

#if STARSIEGE_VERSION >= 1004
   // 1.004 clients append their version number; a 1.003 client's request ends before it and reads as 0.
   if(!reason)
   {
      char squad[256];     // stable build: bounded read, cut to 22 below as before
      char team;
      stream.readString(buf);
      buf[22] = 0;
      stream.readString(squad);
      squad[22] = 0;
      stream.read(&team);
      bool autoDrop = stream.readFlag();
      UInt32 clientVersion = 0;
      if(datalen - (stream.getCurPos() >> 3) > 1)
         stream.read(&clientVersion);
      Console->printf("Connect: request from v1.00%d client", clientVersion);
      if(clientVersion >= g_ssVersionNumber || Console->getBoolVariable("allowOldClients", false))
      {
         ssBuildConnectPacket(vc, clientVersion);
Net::PacketStream *ps = reinterpret_cast<Net::PacketStream *>(vc->userData);
         onPlayerAdd(playerManager, ps->getId(), buf, squad, team, blobLen, blob, autoDrop);
         // stable build: onPlayerAdd copies the blob (handlePlayerVehicleSelect keeps its own new[] copy or
         // reserialises), so the request's buffer is freed here (retail 1.000 0x45C8A0 kept it: a leak per join).
         delete [] (char *) blob;
#line 296
         return;
      }
      else
         reason = "Client upgrade required. Upgrades are available at www.starsiegeplayers.com";
   }
   delete [] (char *) blob;   // stable build: a late reject frees the request's blob too (NULL when none)
#line 301
   vc->reject((BYTE *) reason, strlen(reason) + 1);
#else
   if(!reason)
   {
      char squad[256];     // stable build: bounded read, cut to 22 below as before
      char team;
      ssBuildConnectPacket(vc);
      stream.readString(buf);
      buf[22] = 0;
      stream.readString(squad);
      squad[22] = 0;
      stream.read(&team);
      bool autoDrop = stream.readFlag();
Net::PacketStream *ps = reinterpret_cast<Net::PacketStream *>(vc->userData);
      onPlayerAdd(playerManager, ps->getId(), buf, squad, team, blobLen, blob, autoDrop);
   }
   else
      vc->reject((BYTE *) reason, strlen(reason) + 1);
   delete [] (char *) blob;   // stable build: onPlayerAdd copies it; a reject does not need it
#line 319
#endif
}

// The parent's clients first, then the PlayerPacketStreamClient (told whether this is the server's
// manager, registered, added to the stream and named) and the GhostManager (constructed with its
// flag set, added to the manager and the stream and named); only a server's ghost manager is
// activated.  The server never ghosts anything without that activation.
//@WRITTEN 0x0045e15c ESCSDelegate::addStreamClients
#if STARSIEGE_VERSION >= 1004
Net::PacketStreamClient *ESCSDelegate::addStreamClients(Net::PacketStream *ps)
#else
void ESCSDelegate::addStreamClients(Net::PacketStream *ps)
#endif
{
   Parent::addStreamClients(ps);

   PlayerPacketStreamClient *psc = new PlayerPacketStreamClient(SimGame::get()->getManager(SimGame::SERVER) == manager);
   manager->registerObject(psc);
   ps->addObject(psc);
   ps->assignName(psc, "PlayerPSC");
   psc->updateDemoRecording();

   Net::GhostManager *gm = new Net::GhostManager(true);
   manager->addObject(gm);
   ps->addObject(gm);
   ps->assignName(gm, "GhostManager");
   if(isServer)
      gm->activate();
#if STARSIEGE_VERSION >= 1004
   return gm;
#endif
}

//@WRITTEN 0x0045e224 ESCSDelegate::playDemo
bool ESCSDelegate::playDemo(const char *fileName)
{
   // The original override prepares the shell before the base creates the playback stream.  The
   // ordering is visible: the canvas receives IDGUI_LOADING and renders it once before any demo
   // packet is read.
   // stable build: a recording that still plays ends here, without a word: its clients shared their ids with the
   // new one's, and it read on beside it.  As simDisconnect does; endPlayback() would also call GoToShellRes and open the recordings screen.
   if( SimSet *streams = dynamic_cast<SimSet *>( manager->findObject( PacketStreamSetId ) ) )
      for( SimSet::iterator i = streams->begin(); i != streams->end(); i++ )
      {
         Net::PacketStream *old = dynamic_cast<Net::PacketStream *>( *i );
         if( old && !old->isDeleted() && old->getStreamMode() == Net::PacketStream::PlaybackMode )
            old->deleteObject();   // only marked here, taken away after this event
      }
#line 358
   Console->evaluate( "cdAudioStop();", true, 0, 0 );
   SimGui::Canvas *canvas =
      static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   Console->evaluate( "clientCursorOff();", true, 0, 0 );
   Console->setBoolVariable( "$Gui::PlayingDemo", true );
   canvas->onMessage( 0, IDGUI_LOADING );
   forceRenderSingleFrame();
   playerManager->destroyObjectArrayOfArrays();

   if( !Parent::playDemo( fileName ) )
      return false;

#if STARSIEGE_VERSION >= 1004
   // stable build: the protocol version a recording is read with until its own
   // version record (written since this build) says otherwise.  Files from 1.000-1.003 and from a 1.004
   // client on a 1.003 server need 0 (stock 1.004's behaviour, the default); a file a stock 1.004 client
   // recorded on a 1.004 server needs 4: `$playRecordingVersion = 4;` before playing it.
   {
      const int assumed = Console->getIntVariable( "$playRecordingVersion", 0 );
      Net::GhostManager *ghosts = (Net::GhostManager *) manager->findObject( GhostManagerId );
      if( ghosts )
         ghosts->setRemoteVersion( assumed > 0 ? assumed : 0 );
   }
#endif
#line 369

   ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->activate();
   return true;
}

//@WRITTEN 0x0045e2d0 buildConnectPacket
// The printed size is a local of its own (1.004's frame: its table entry puts the ghost manager below the
// register cut; 1.003 compiles either form alike).
#if STARSIEGE_VERSION >= 1004
void ESCSDelegate::ssBuildConnectPacket(DNet::VC *vc, int clientVersion)
#else
void ESCSDelegate::ssBuildConnectPacket(DNet::VC *vc)
#endif
{
   Net::PacketStream *stream = new Net::PacketStream(vc, Net::PacketStream::ReplyMode, NULL);
   int id = managerIdGenerator.alloc();
   manager->addObject(stream, id);

   BitStream reply(vc->getDataBuffer(), 200);
   reply.writeInt(id, 32);
   reply.writeInt(manager->getId(), 32);

   size_t nameLen = strlen(gServerSettings.serverName);
   reply.write(UInt8(nameLen));
   reply.write(nameLen, gServerSettings.serverName);

   reply.write(gServerSettings.maxPlayers);
   reply.write(gServerSettings.spawnLimit);
   reply.write(gServerSettings.fragLimit);
   reply.write(gServerSettings.missionMinutes);
   reply.write(gServerSettings.maxTechLevel);
   reply.write(gServerSettings.maxCombatValue);
   reply.write(gServerSettings.maxMass);
   reply.write(gServerSettings.teamCombatCap);
   reply.write(gServerSettings.teamMassCap);
   reply.write(UInt8(gServerSettings.teamsEnabled));
   reply.write(gServerSettings.dropInAllowed);
   reply.write(gServerSettings.allowMixedTech);
   reply.write(UInt8(!gServerSettings.teamsEnabled ? 0x0f : gServerSettings.allowedTeamMask));
   reply.write(gServerSettings.vehicleReserialise);
   reply.write(Point2F(gServerSettings.worldBoundsX, gServerSettings.worldBoundsY).x);
   reply.write(Point2F(gServerSettings.worldBoundsX, gServerSettings.worldBoundsY).y);
   packTeamHostility(&reply);

   VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
   reply.write(UInt8(defs->size()));
   Vector<SSPermissionEntry> permissions;
   int i;
   for(i = 0; i < defs->size(); i++)
   {
      SSPermissionEntry entry;
      entry.id = (*defs)[i]->definitionId;
      entry.allowed = (*defs)[i]->allowed;
      permissions.push_back(entry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   for(i = 0; i < permissions.size(); i++)
      reply.writeFlag(permissions[i].allowed);

   permissions.clear();
   VectorPtr<SSComponent *> *components = &g_ssComponentEntries;
   reply.write(UInt8(components->size()));
   for(i = 0; i < components->size(); i++)
   {
      SSPermissionEntry entry;
      entry.id = (*components)[i]->key;
      entry.allowed = (*components)[i]->allowed;
      permissions.push_back(entry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   for(i = 0; i < permissions.size(); i++)
      reply.writeFlag(permissions[i].allowed);

   permissions.clear();
   VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
   reply.write(UInt8(types->size()));
   for(i = 0; i < types->size(); i++)
   {
      SSPermissionEntry entry;
      entry.id = (*types)[i]->weaponId;
      entry.allowed = (*types)[i]->allowed;
      permissions.push_back(entry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   for(i = 0; i < permissions.size(); i++)
      reply.writeFlag(permissions[i].allowed);

#if STARSIEGE_VERSION >= 1004
   // a 1.004 client gets the server's version number; a 1.003 one (version 0) a reply it can read
   if(clientVersion > 0)
      reply.write(g_ssVersionNumber);
#endif
   int size = reply.getBytePtr() - vc->getDataBuffer();
   Console->printf("connect size: %d", size);
   vc->accept(vc->getDataBuffer(), reply.getBytePtr() - vc->getDataBuffer());
#if STARSIEGE_VERSION >= 1004
   Net::PacketStreamClient *ghostManager = addStreamClients(stream);
   ghostManager->setRemoteVersion(clientVersion);
#else
   addStreamClients(stream);
#endif
   vc->userData = (DWORD) stream;
}

// The connect reply.  It reads the reply buildConnectPacket wrote, field for field, applying each
// value as it goes: the server's name and limits, the team table and the three content-permission
// runs.  The datablock store is the static gCampaignDataBlocks.
//@WRITTEN 0x0045e9cc ESCSDelegate::onConnectionAccepted
void ESCSDelegate::onConnectionAccepted(DNet::VC *vc, BYTE *data, int datalen)
{
   // an accept from anywhere but the address this delegate dialled is printed and ignored.
   if( strcmp( vc->getAddressString(), mConnectAddress ) != 0 )
   {
      Console->printf( SimTagDictionary::getString( IDSTR_IGNORE_CONNECT ),   // IDSTR_IGNORE_CONNECT
                       vc->getAddressString(), mConnectAddress );
      return;
   }

   Console->setBoolVariable("$Gui::LoadedSavedVehicle", true);
   Console->setBoolVariable("$Gui::PlayingDemo", false);

   BitStream bs(data, datalen);

   UInt32 manId = bs.readInt(32);
   UInt32 remoteId = bs.readInt(32);

   SimGroupObjectIdEvent groupIdEvent( manId );
   manager->processEvent( &groupIdEvent );

   const char *demoFileName = Console->getVariable("recorderFileName");
   Net::PacketStream *pstream;

   if(demoFileName[0])
      pstream = new Net::PacketStream(vc, Net::PacketStream::RecordMode, demoFileName);
   else
      pstream = new Net::PacketStream(vc, Net::PacketStream::NormalMode, NULL);

   Console->setVariable("recorderFileName", "");
   manager->addObject(pstream, remoteId);

#if STARSIEGE_VERSION >= 1004
   Net::PacketStreamClient *ghostManager = addStreamClients(pstream);
#else
   addStreamClients(pstream);
#endif
   vc->userData = (DWORD) pstream;

   UInt8 nameLength;
   bs.read( &nameLength );
   char name[64];
   bs.read( nameLength, name );
   name[ nameLength ] = 0;
   if( name[0] )
   {
      strncpy( gServerSettings.serverName, name ? name : "", 63 );
      gServerSettings.serverName[63] = 0;
   }

   Int32 raw;
   bs.read( &raw );
   Int32 maxPlayers = raw;
   gServerSettings.maxPlayers = maxPlayers > 0 ? maxPlayers : 8;
   bs.read( &raw );
   Int32 spawnLimit = raw;
   gServerSettings.spawnLimit = spawnLimit > 0 ? spawnLimit : 0;
   bs.read( &raw );
   Int32 fragLimit = raw;
   gServerSettings.fragLimit = fragLimit > 0 ? fragLimit : 0;
   bs.read( &raw );
   Int32 minutes = raw;
   gServerSettings.missionMinutes = minutes > 0 ? minutes : 0;
   bs.read( &raw );
   Int32 techLevel = raw;
   gServerSettings.maxTechLevel = techLevel > 0 ? techLevel : 0;

   float rawLimit;
   bs.read( &rawLimit );
   Int32 combat = (Int32) rawLimit;
   gServerSettings.maxCombatValue = (float) combat > 0.0f ? (float) combat : 0.0f;
   bs.read( &rawLimit );
   Int32 mass = (Int32) rawLimit;
   gServerSettings.maxMass = (float) mass > 0.0f ? (float) mass : 0.0f;
   bs.read( &rawLimit );
   Int32 teamCombat = (Int32) rawLimit;
   gServerSettings.teamCombatCap = (float) teamCombat > 0.0f ? (float) teamCombat : 0.0f;
   bs.read( &rawLimit );
   Int32 teamMass = (Int32) rawLimit;
   gServerSettings.teamMassCap = (float) teamMass > 0.0f ? (float) teamMass : 0.0f;

   bool flag;
   flag = readByteFlag( bs );
   setTeamsEnabled( flag );
   flag = readByteFlag( bs );
   setDropInAllowed( flag );
   flag = readByteFlag( bs );
   setAllowMixedTech( flag );
   UInt8 teamMask;
   bs.read( &teamMask );
   setAllowedTeamMask( teamMask );
   flag = readByteFlag( bs );
   setVehicleReserialise( flag );

   Point2F bounds;
   bs.read( &bounds.x );
   bs.read( &bounds.y );
   Point2F copy( bounds );
   gServerSettings.worldBoundsX = copy.x;
   gServerSettings.worldBoundsY = copy.y;

   unpackTeamHostility( &bs );

   // The three permission runs.  Each is built into one Vector of keys, sorted by key descending to recover the
   // order the server wrote the bits in, and read one flag per key.
   VectorPtr<VehicleDefinition *> *defs = &gSsVehicleDefinitions;
   Vector<SSPermissionEntry> permissions;
   Int32 i;

   for(i = 0; i < defs->size(); i++)
   {
      SSPermissionEntry vehicleEntry;
      vehicleEntry.id = (*defs)[i]->definitionId;
      permissions.push_back(vehicleEntry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   UInt8 count;
   bs.read( &count );
   for(i = 0; i < count; i++)
   {
      // Stock crash (1.003 0x45e9cc, the //@WRITTEN tag above): permissions[i] is read past permissions.size() when the server
      // sends more entries than this client has ids (uninitialised heap in the vehicle run, stale ids from the previous run in the
      // weapon and sensor runs).  The bound fixes it; the null test backs it up.  The flag is read in any case, so the stream stays
      // in step, and flags are matched by position after the descending sort: a server with extra ids still assigns flags by
      // position as stock and memstar do.  (memstar ExeFixes.cpp MultiPointer ptrMissingVehicleID_Crash / _Crash2, lines 1484 and 1500.)
      VehicleDefinition *definition = i < permissions.size() ? ssVehicleDefRecord( permissions[i].id ) : 0;
      const bool vehicleAllowed = bs.readFlag();
      if( definition == 0 )
         continue;
      definition->allowed = vehicleAllowed;
#line 599
      for(int j = 0; j < g_ssClientVehicleBlacklistCount; j++)
      {
         if( definition->definitionId == g_ssClientVehicleBlacklist[ j ] )
         {
            definition->allowed = 0;
            break;
         }
      }
   }

   permissions.clear();
   VectorPtr<SSComponent *> *components = &g_ssComponentEntries;
   for(i = 0; i < components->size(); i++)
   {
      SSPermissionEntry componentEntry;
      componentEntry.id = (*components)[i]->key;
      permissions.push_back(componentEntry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   bs.read( &count );
   for(i = 0; i < count; i++)
   {
      // Same bound and null test as the vehicle run: the server may send more sensor entries than permissions.size(); the flag
      // is read in any case, flags go by position (memstar ExeFixes.cpp ptrClientConnectGetSensorMiscount, line 1447).
      SSComponent *component = i < permissions.size() ? findRegistryEntryByKey( permissions[i].id ) : 0;
      const bool componentAllowed = bs.readFlag();
      if( component != 0 )
         component->allowed = componentAllowed;
#line 623
   }

   permissions.clear();
   VectorPtr<SSWeaponTypeDefinition*> *types = &gSsWeaponTypes;
   for(i = 0; i < types->size(); i++)
   {
      SSPermissionEntry weaponEntry;
      weaponEntry.id = (*types)[i]->weaponId;
      permissions.push_back(weaponEntry);
   }
   m_qsort(permissions.address(), permissions.size(), sizeof(SSPermissionEntry), compareIntsDescending);
   bs.read( &count );
   for(i = 0; i < count; i++)
   {
      // Same bound and null test as the vehicle run: the server may send more weapon entries than permissions.size(); the flag
      // is read in any case, flags go by position (memstar ExeFixes.cpp ptrClientConnectGetWeaponMiscount, line 1429).
      SSWeaponTypeDefinition *weapon = i < permissions.size() ? findGlobalTypeById( permissions[i].id ) : 0;
      const bool weaponAllowed = bs.readFlag();
      if( weapon != 0 )
         weapon->allowed = weaponAllowed;
#line 639
   }

#if STARSIEGE_VERSION >= 1004
   // a 1.004 server appends its version number; a 1.003 server's accept ends before it and reads as 0
   UInt32 serverVersion = 0;
   int bytesRead = bs.getCurPos() >> 3;
   if(datalen - bytesRead > 1)
      bs.read(&serverVersion);
   Console->printf("Accept: Server Version 1.00%d detected", serverVersion);
   ghostManager->setRemoteVersion(serverVersion);
   // stable build: a recording also notes the version the server's packets come in.
   // Stock 1.004 wrote none, and its playback read every file as version 0, so a recording made on a 1.004
   // server did not play back.  Written before any packet is
   // recorded; stock players skip the record (FearPlayerPSC.cpp RecorderTagNetVersion).
   ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->recordNetVersion( serverVersion );
#line 649
#endif

   // reset the playerManager
   playerManager->destroyObjectArrayOfArrays();

   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   if( !gCampaignRoster.saveGameLoaded )
   {
      canvas->onMessage( 0, SS_CSD_IDGUI_WAIT_ROOM );
      Console->evaluate( "InitQuickChat();", true, 0, 0 );
   }
   Console->setBoolVariable( "Gui::AllStaticsGhosted", false );
   ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->activate();
   ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssSetStreamTimeBase( manager->getCurrentTime() );

   playerManager->requestScoreInfo( 0 );
}

// 212 bytes.  Entered by simConnect when the dialled address is "LOOPBACK": the live packet prefs are
// stashed in the delegate and replaced by the loopback ones.  restoreNetPrefs puts them back.
//@WRITTEN 0x0045f3fc overrideNetPrefsForLoopback
void ESCSDelegate::overrideNetPrefsForLoopback()
{
   mNetPrefsOverridden = true;
   mSavedPacketRate = Console->getIntVariable("pref::PacketRate", 10);
   mSavedPacketSize = Console->getIntVariable("pref::PacketSize", 200);
   Console->setIntVariable("pref::PacketRate", Console->getIntVariable("pref::LoopbackPacketRate", 30));
   Console->setIntVariable("pref::PacketSize", Console->getIntVariable("pref::LoopbackPacketSize", 1024));
}

// 72 bytes.
//@WRITTEN 0x0045f488 restoreNetPrefs
void ESCSDelegate::restoreNetPrefs()
{
   if(mNetPrefsOverridden)
   {
      mNetPrefsOverridden = false;
      Console->setIntVariable("pref::PacketRate", mSavedPacketRate);
      if(!gCampaignRoster.saveGameLoaded)
         Console->setIntVariable("pref::PacketSize", mSavedPacketSize);
   }
}

//@WRITTEN 0x0045f4d0 updateObject
bool ESCSDelegate::simConnect(const char *transportAddress)
{
   if(isServer)
      return false;

   if(!strcmp("LOOPBACK", transportAddress))
      overrideNetPrefsForLoopback();

   char buf[23];
   buf[22] = 0;
   BYTE buffer[DNet::MaxPacketSize];
   BitStream bstream(buffer, DNet::MaxPacketSize);

   bstream.write(4, ssGameTag);
   bstream.writeString(ssGameVersion);

   const char *var = Console->getVariable("$client::Password");
   strncpy(buf, var ? var : "", 22);
   bstream.writeString(buf);

   Vehicle *vehicle = loadVehicleDefinition(Console->getVariable("$client::Vehicle"), manager);
   if(bstream.writeFlag(vehicle != NULL))
   {
      BYTE vbuf[256];
      MemRWStream vstream(256, vbuf);
      vehicle->store(vstream, 0);
      int size = vstream.getPosition();
      bstream.writeInt(size, 8);
      bstream.write(size, vbuf);
      delete vehicle;
   }

   BYTE count = gSsVehicleDefinitions.size();
   bstream.write(count);
   count = gSsWeaponTypes.size();
   bstream.write(count);
   count = g_ssComponentEntries.size();
   bstream.write(count);

   var = Console->getVariable("$client::Name");
   strncpy(buf, var ? var : "no name", 22);
   bstream.writeString(buf);

   var = Console->getVariable("$client::SquadName");
   strncpy(buf, var ? var : "no name", 22);
   bstream.writeString(buf);

   bstream.write(BYTE(Console->getIntVariable("$client::Team", 0)));
   bstream.writeFlag(Console->getBoolVariable("$client::autoDrop", true));

   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   if(canvas->getContentControl()->getTag() != IDBMP_LOADING)
   {
      canvas->onMessage(0, IDGUI_LOADING);
      forceRenderSingleFrame();
   }
#if STARSIEGE_VERSION >= 1004
   // the version number goes last, where a 1.003 server stops reading (onConnectionRequested)
   if(g_ssVersionNumber >= 4)
      bstream.write(g_ssVersionNumber);
#endif

   if(connect(transportAddress, buffer, bstream.getBytePtr() - buffer))
   {
      strcpy(mConnectAddress, transportAddress);
      return true;
   }
   return false;
}

// Only while the server connection object exists on this manager: stops the CD audio, lets the
// parent tear the connection down, looks up the canvas (the result is not used) and stops the
// coordinator.  The dialled address is cleared either way.
//@WRITTEN 0x0045f848 ESCSDelegate::simDisconnect
void ESCSDelegate::simDisconnect()
{
   if( manager->findObject( ServerManagerId ) )
   {
      Console->evaluate( "cdAudioStop();", true, 0, 0 );
      Parent::simDisconnect();
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();
   }
   mConnectAddress[ 0 ] = 0;
}

// The client's mission start after the server's always-ghosted objects have arrived: the map and
// statics-ghosted flags, the recording's preload request, the campaign's saved vehicle and ready
// flag to the server, the three HUD timers, the packet prefs back.  The server side does nothing.
// The tail is the mission editor's (a world is up and $ME::EnableMissionEditor is set).
//@WRITTEN 0x0045f8b4 ESCSDelegate::onGhostAlwaysDone
void ESCSDelegate::onGhostAlwaysDone(Net::PacketStream *pstream)
{
   if(!isServer)
   {
      Console->setBoolVariable("$Gui::RebuildMap", true);
      Console->setBoolVariable("Gui::AllStaticsGhosted", true);
      if(SimGame::isRecording)
         postPreloadRequest(playerManager);
      if(gCampaignRoster.saveGameLoaded)
      {
         if(!Console->getBoolVariable("$Gui::PlayingDemo", false))
         {
            Console->setBoolVariable("$Gui::RebuildMap", true);
            reapplySavedDepotVehicle(playerManager);
         }
      }
      Console->evaluate("setHudTimer(-1,1,\"\",1);", true, 0, 0);
      Console->evaluate("setHudTimer(-1,1,\"\",2);", true, 0, 0);
      Console->evaluate("setHudTimer(-1,1,\"\",3);", true, 0, 0);
      restoreNetPrefs();
      if(SimGame::get()->getWorld(SimGame::SERVER))
      {
         if(Console->getBoolVariable("$ME::EnableMissionEditor", false))
         {
            Console->evaluate("$SimGui::firstPreRender = true;", true, 0, 0);
            Console->evaluate("loadSky();", true, 0, 0);
            Console->evaluate("flushTextureCache();", true, 0, 0);
            if(Console->getBoolVariable("$ME::Loaded", false))
               Console->evaluate("MEMode();", true, 0, 0);
         }
      }
   }
}

//@WRITTEN 0x0045fa10 ESCSDelegate::onAdd
bool ESCSDelegate::onAdd()
{
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      gServerCSDelegate = this;

      const char *mission = Console->getVariable( "$server::Mission" );
      strncpy( gServerSettings.serverName, mission ? mission : "", sizeof( gServerSettings.serverName ) - 1 );
      gServerSettings.serverName[ sizeof( gServerSettings.serverName ) - 1 ] = 0;

      {
         Int32 limit = Console->getIntVariable( "$server::MaxPlayers", 8 );
         if( limit <= 0 )
            limit = 8;
         gServerSettings.maxPlayers = limit;
      }

      {
         Int32 limit = Console->getIntVariable( "$server::SpawnLimit", 0 );
         if( limit <= 0 )
            limit = 0;
         gServerSettings.spawnLimit = limit;
      }

      {
         Int32 limit = Console->getIntVariable( "$server::FragLimit", 0 );
         if( limit <= 0 )
            limit = 0;
         gServerSettings.fragLimit = limit;
      }

      Int32 minutes = Console->getIntVariable( "$server::TimeLimit", 0 );
      if( minutes <= 0 || minutes > 0x5a0 )
         minutes = 0x5a0;
      if( minutes <= 0 )
         minutes = 0;
      gServerSettings.missionMinutes = minutes;

      {
         Int32 limit = Console->getIntVariable( "$server::TechLevelLimit", 0 );
         if( limit <= 0 )
            limit = 0;
         gServerSettings.maxTechLevel = limit;
      }

      Int32 combat = (Int32) Console->getFloatVariable( "$server::CombatValueLimit", 0.0f );
      gServerSettings.maxCombatValue = (float) combat > 0.0f ? (float) combat : 0.0f;       // below or at zero becomes zero

      Int32 mass = (Int32) Console->getFloatVariable( "$server::MassLimit", 0.0f );
      gServerSettings.maxMass = (float) mass > 0.0f ? (float) mass : 0.0f;       // below or at zero becomes zero

      Int32 teamCombat = (Int32) Console->getFloatVariable( "$server::TeamCombatValueLimit", 0.0f );
      gServerSettings.teamCombatCap = (float) teamCombat > 0.0f ? (float) teamCombat : 0.0f;       // below or at zero becomes zero

      Int32 teamMass = (Int32) Console->getFloatVariable( "$server::TeamMassLimit", 0.0f );
      gServerSettings.teamMassCap = (float) teamMass > 0.0f ? (float) teamMass : 0.0f;       // below or at zero becomes zero

      gServerSettings.dropInAllowed = Console->getBoolVariable( "$server::DropInProgress", true );
      gServerSettings.teamsEnabled = Console->getBoolVariable( "$server::TeamPlay", false );
      gServerSettings.allowMixedTech = Console->getBoolVariable( "$server::AllowMixedTech", true );
      gServerSettings.vehicleReserialise = Console->getBoolVariable( "$server::FactoryVehOnly", false );

      UInt8 allowedTeams = 0;
      if( Console->getBoolVariable( "$server::AllowTeamRed", true ) )    allowedTeams |= 0x04;
      if( Console->getBoolVariable( "$server::AllowTeamYellow", true ) ) allowedTeams |= 0x01;
      if( Console->getBoolVariable( "$server::AllowTeamBlue", true ) )   allowedTeams |= 0x02;
      if( Console->getBoolVariable( "$server::AllowTeamPurple", true ) ) allowedTeams |= 0x08;
      setAllowedTeamMask( allowedTeams );

      Point2F bounds( -4096.0f, 4096.0f );
      Point2F copy( bounds );
      gServerSettings.worldBoundsX = copy.x;
      gServerSettings.worldBoundsY = copy.y;
      if( gServerSettings.teamsEnabled )
         resetTeamHostilityStandard();
      else
         resetTeamHostilityFreeForAll();
   }
   else
      gClientCSDelegate = this;

   mConnectAddress[ 0 ] = 0;
   versionVar();
   writePreferenceGuarded( 0, &mDetectedCpuClass, 0, 0 );
   return Parent::onAdd();
}

// A rejection from anywhere but the server this delegate dialled is printed and ignored.
// Otherwise the shell is restored, the script named by $Gui::OnErrScreen runs, the reason becomes
// $Dlg::Error, the cursor comes back, the error screen opens, the coordinator stops and the
// parent finishes.
//@WRITTEN 0x0045fd7c ESCSDelegate::onConnectionRejected
void ESCSDelegate::onConnectionRejected(DNet::VC *vc, BYTE *data, int datalen)
{
   if( strcmp( vc->getAddressString(), mConnectAddress ) != 0 )
   {
      Console->printf( SimTagDictionary::getString( IDSTR_IGNORE_REJECT ), vc->getAddressString(), mConnectAddress );
      return;
   }
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   Console->evaluate( "GoToShellRes();", false, 0, 0 );
   Console->evaluate( Console->getVariable( "Gui::OnErrScreen" ), false, 0, 0 );
   char buf[ 1024 ], reason[ 512 ];   // stable build: the server's text is bounded and need not end with a 0
   { int n = data && datalen > 0 ? min( datalen, 511 ) : 0; memcpy( reason, data, n ); reason[ n ] = 0; } _snprintf( buf, sizeof( buf ) - 1, SimTagDictionary::getString( manager, IDSTR_CONNECTION_REJECTED ), reason ); buf[ sizeof( buf ) - 1 ] = 0;
   Console->setVariable( "Dlg::Error", buf );
   Console->evaluate( "clientCursorOn();", true, 0, 0 );
   canvas->onMessage( 0, IDDLG_ERROR );
   ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();
   Parent::onConnectionRejected( vc, data, datalen );
}

// stable build : the server removes a player (PlayerManager::onPlayerRemove, which runs the script's
// player::onRemove) BEFORE it hangs up.  A kick() or ban() of that same player from inside that callback (stock 1.004
// fault; SCRIPT_FACTS 49) ran a second removal and hang-up there: onPlayerRemove re-entered with the outer call's
// roster iterator, the VC was disconnected and the stream's id freed and the stream deleted, and then the outer call
// read getVC() (NULL after connectionDied), freed the id again and deleted the stream twice.  Each server removal now
// marks the player's id while onPlayerRemove runs; a kick of a marked id does nothing (the outer call hangs up), a
// ban of a marked id records the ban and leaves the hang-up to the outer call.  Nothing on the wire changes: the
// player gets one disconnect, the outer call's.  Other players can still be kicked from the callback.
enum { REMOVING_MAX = 8 };
static int sRemovingIds[ REMOVING_MAX ];
static int sRemovingN = 0;

static bool playerRemovalUnderWay(int id)
{
   for(int i = 0; i < sRemovingN; i++)
      if(sRemovingIds[ i ] == id)
         return true;
   return false;
}

static void removePlayerMarked(PlayerManager *pm, int id)
{
   bool marked = sRemovingN < REMOVING_MAX;   // deeper nesting than 8 runs unmarked, as stock
   if(marked)
      sRemovingIds[ sRemovingN++ ] = id;
   pm->onPlayerRemove(id);
   if(marked)
      sRemovingN--;
}

#line 930
// A packet stream died of a bad packet.  The server names the offender, drops its player if the
// roster still holds it and hangs up with the reason.  A client lets the parent tell the script,
// renumbers its manager, frees the roster, returns to the shell, stops the coordinator, tears
// down a server it created, and shows the error dialog.
//@WRITTEN 0x0045febc ESCSDelegate::onConnectionError
void ESCSDelegate::onConnectionError(Net::PacketStream *pstream, const char *string)
{
   if(manager->isServer())
   {
      char buf[ 512 ];
      Console->printf("BAD_PACKET_RECEIVED: %d (%s)", pstream->getId(), pstream->getVC()->getAddressString());
      for(int i = 0; i < playerManager->playerReps.size(); i++)
      {
         if(playerManager->getPlayerRep( i )->id == pstream->getId())
         {
            removePlayerMarked(playerManager, pstream->getId());   // a kick/ban inside it is not a second hang-up
            break;
         }
      }
      sprintf(buf, SimTagDictionary::getString(IDSTR_ADN_BAD_PACKET_ERROR));
      pstream->getVC()->disconnect((BYTE *) buf, strlen(buf) + 1);
      managerIdGenerator.free(pstream->getId());   // stable build: as kick; the id was never handed back
#line 951
      pstream->connectionDied();
      pstream->deleteObject();
   }
   else
   {
      Parent::onConnectionError(pstream, string);
      SimGroupObjectIdEvent groupIdEvent( 0 );
      manager->processEvent( &groupIdEvent );
      playerManager->destroyObjectArrayOfArrays();
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      Console->evaluate( "GoToShellRes();", false, 0, 0 );
      Console->evaluate( "clientCursorOn();", true, 0, 0 );
      ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();
      if( Console->getBoolVariable( "$Gui::ServerCreated", false ) )
         Console->evaluate( "deleteServer();", false, 0, 0 );
      Console->setVariable( "$Dlg::Error", string );
      canvas->onMessage( 0, IDGUI_MAIN_MENU );
      canvas->onMessage( 0, IDDLG_ERROR );
   }
}

// A drop from anywhere but the server this delegate dialled is printed and ignored (the parent is
// not called).  Otherwise the client returns to the shell: no Starsiege script handles a dropped
// connection, and staying on the play screen while the parent deletes the connection and its ghosts
// leaves the render context looking up a terrain that is gone.
//@WRITTEN 0x004600b0 ESCSDelegate::onConnectionDropped
void ESCSDelegate::onConnectionDropped(DNet::VC *vc, BYTE *data, int datalen, bool timeout)
{
   Net::PacketStream *pstream = (Net::PacketStream *) vc->userData;

   if(isServer)
   {
      // This tree's PlayerManager removes a client by id through clientDropped.
      if(pstream)
         removePlayerMarked(playerManager, pstream->getId());   // stable build : as onConnectionError
   }
   else
   {
      Console->evaluate( "cdAudioStop();", true, 0, 0 );

      if( strcmp( vc->getAddressString(), mConnectAddress ) != 0 )
      {
         Console->printf( SimTagDictionary::getString( IDSTR_IGNORE_CONNECT_DROP ),   // IDSTR_IGNORE_CONNECT_DROP
                          vc->getAddressString(), mConnectAddress );
         return;
      }
      SimGroupObjectIdEvent groupIdEvent( 0 );
      manager->processEvent( &groupIdEvent );

      playerManager->destroyObjectArrayOfArrays();

      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      Console->evaluate( "GoToShellRes();", false, 0, 0 );
      Console->evaluate( "clientCursorOn();", true, 0, 0 );
      ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->deactivate();

      if( gCampaignRoster.saveGameLoaded )
      {
         if( gCampaignRoster.saveGameLoaded && gCampaignRoster.campaign->isTraining )
            canvas->onMessage( 0, SS_CSD_IDGUI_TRAINING );
         else
         {
            ensureMissionBriefLoaded();
            bool allDone = stricmp( Console->evaluate( "missionObjStatus();", true, 0, 0 ),
                                    "ALL_COMPLETED" ) == 0;
            if( allDone &&
                gSsCurrentMissionBrief->preDebriefRec &&
                *gSsCurrentMissionBrief->preDebriefRec )
            {
               PlayerManager *recipient = playerManager;
               SimMessageEvent *event = new SimMessageEvent;
               event->message = SSMissionMsg_PlayDemo;
               recipient->postCurrentEvent( event );
            }
            else
               canvas->onMessage( 0, SS_CSD_IDGUI_DEBRIEF );
         }
      }
      else if( !Console->getBoolVariable( "$Gui::ServerCreated", false ) )
      {
         char buf[1024];   // stable build: the text from the server is bounded and need not end with a 0
         if( data && datalen > 0 )
            { _snprintf( buf, sizeof( buf ) - 1, "%s %.*s", SimTagDictionary::getString( IDSTR_CONNECTION_LOST ), (int) min( datalen, 800 ), (const char *) data ); buf[ sizeof( buf ) - 1 ] = 0; }   // IDSTR_CONNECTION_LOST
         else
            strcpy( buf, SimTagDictionary::getString( IDSTR_CONNECTION_LOST ) );
         Console->setVariable( "$Dlg::Error", buf );
         canvas->onMessage( 0, IDGUI_MAIN_MENU );
         canvas->onMessage( 0, IDDLG_ERROR );
      }
      else if( Console->getBoolVariable( "$Gui::AbortCampaign", false ) )
         canvas->onMessage( 0, IDGUI_MAIN_MENU );

      if( !pstream && timeout )
         Console->printf( SimTagDictionary::getString( IDSTR_CANNOT_CONNECT_TIME ), vc->getAddressString() );   // IDSTR_CANNOT_CONNECT_TIME
   }

   Parent::onConnectionDropped( vc, data, datalen, timeout );
}

// A direct query ('p' ping, 'r' info) of exactly three bytes is answered at once on the transport it came in on
// with the matching letter, the two key bytes, the game name and version, the host name, the flag bytes and the player count; the
// information query adds the match limits and the player rows that fit.  Any other packet is the parent's.
//@WRITTEN 0x0046043c ESCSDelegate::onGameInfoPacket
void ESCSDelegate::onGameInfoPacket(const char *transportAddress, BYTE *data, int datalen)
{
   if(data[0] == 'p' || data[0] == 'r')
   {
      if(datalen == 3)
      {
         char name[ 23 ];
         char buf[ 1500 ];
         name[ 22 ] = 0;
         MemRWStream strm(0x578, buf);
         if(data[0] == 'p')
            strm.write((UInt8) 'q');
         else
            strm.write((UInt8) 's');
         strm.write((UInt8) data[1]);
         strm.write((UInt8) data[2]);
         strm.write((UInt8) 'r');
         strm.writeString("Starsiege");
         strm.writeString(ssGameVersion);
         const char *text = Console->getVariable("$server::HostName");
         strncpy(name, *text ? text : SimTagDictionary::getString(IDSTR_NO_NAME), 0x16);
         strm.writeString(name);
         text = Console->getVariable("$server::Password");
         strm.write((UInt8) (*text != 0));
         strm.write((UInt8) Console->getBoolVariable("$server::Dedicated", false));
         strm.write((UInt8) gServerSettings.dropInAllowed);
         strm.write((UInt8) playerManager->missionStarted);
         strm.write((UInt32) playerManager->playerReps.size());
         strm.write((UInt32) gServerSettings.maxPlayers);
         strm.write((UInt8) gServerSettings.teamsEnabled);
         if(data[0] == 'r')
         {
            strncpy(name, gServerSettings.serverName, 0x16);
            strm.writeString(name);
            strm.write((UInt16) mPacketVersion);
            strm.write((UInt8) gServerSettings.vehicleReserialise);
            strm.write((UInt8) gServerSettings.allowMixedTech);
            strm.write((UInt32) gServerSettings.spawnLimit);
            strm.write((UInt32) gServerSettings.fragLimit);
            strm.write((UInt32) gServerSettings.missionMinutes);
            strm.write((UInt32) gServerSettings.maxTechLevel);
            strm.write(gServerSettings.maxCombatValue);
            strm.write(gServerSettings.maxMass);
            UInt32 count = playerManager->playerReps.size();
            int left = 0x578 - strm.getPosition();
            UInt32 room = left / 0x18;
            Console->printf(SimTagDictionary::getString(IDSTR_SENDING_PLAYERS), count);
            if(room < count)
               count = room;
            strm.write(count);
            for(UInt32 i = 0; i < count; i++)
            {
               PlayerRep *rep = playerManager->playerReps[ i ];
               strncpy(name, rep->name, 0x16);
               strm.writeString(name);
               strm.write((UInt8) rep->team);
            }
         }
         send(transportAddress, (BYTE *)buf, strm.getPosition());
         return;
      }
   }
   Parent::onGameInfoPacket(transportAddress, data, datalen);
}

// The game-info payload: tag, version, host name, the match's limits and the player rows that still fit the packet.
//@WRITTEN 0x004608ec ESCSDelegate::writeServerInfoResponse
void ESCSDelegate::writeServerInfoResponse(BitStream &strm, UInt8 *packetStart)
{
   char buf[ 23 ];
   buf[ 22 ] = 0;
   strm.write(4, ssGameTag);
   strm.writeString(ssGameVersion);
   const char *text = Console->getVariable("$server::HostName");
   strncpy(buf, *text ? text : SimTagDictionary::getString(IDSTR_NO_NAME), 0x16);
   strm.writeString(buf);
   Int32 one = 1;
   strm.write(one);
   strncpy(buf, gServerSettings.serverName, 0x16);
   strm.writeString(buf);
   UInt32 flags = 0;
   text = Console->getVariable("$server::Password");
   if(*text)
      flags |= 1;
   if(Console->getBoolVariable("$server::Dedicated", false))
      flags |= 2;
   if(gServerSettings.dropInAllowed)
      flags |= 4;
   if(playerManager->missionStarted)
      flags |= 8;
   if(Console->getBoolVariable("$server::dynamix", false))
      flags |= 0x10;
   if(Console->getBoolVariable("$server::wonnet", false))
      flags |= 0x20;
   flags |= g_ssVersionNumber << 24;
   strm.write((Int32) flags);
   strm.write((Int32) mDetectedCpuClass);
   strm.write((UInt8) (gServerSettings.teamsEnabled ? 2 : 1));
   strm.write((Int32) gServerSettings.spawnLimit);
   strm.write((Int32) gServerSettings.fragLimit);
   strm.write((Int32) gServerSettings.missionMinutes);
   strm.write((Int32) gServerSettings.maxPlayers);
   strm.write((Int32) gServerSettings.maxTechLevel);
   strm.write(gServerSettings.maxCombatValue);
   strm.write(gServerSettings.maxMass);
   strm.write((Int32) playerManager->playerReps.size());
   Int32 rows = playerManager->playerReps.size();
   UInt32 left = 0x5dc - (strm.getBytePtr() - packetStart) - 10;
   Int32 room = left / 0x1c;
   Console->printf(SimTagDictionary::getString(IDSTR_SENDING_PLAYERS), rows);
   if(room < rows)
      rows = room;
   strm.write((Int32) rows);
   for(Int32 i = 0; i < rows; i++)
   {
      PlayerRep *rep = playerManager->playerReps[ i ];
      strncpy(buf, rep->name, 0x16);
      strm.writeString(buf);
      strm.write((UInt8) rep->team);
      strm.write((Int32) rep->selectedVehicleDefinitionId);
   }
}

// The answering server's record out of a game-info packet: 2 when the tag is not "es3a", 1 when the version is not
// "V 001.000r" (the record then holds only the names), else 0 with every field read.
//@WRITTEN 0x00460c3c ESCSDelegate::readServerInfoResponse
int ESCSDelegate::readServerInfoResponse(const Net::CSDelegate::GameInfo &gameInfo, GameInfo &rec)
{
   BitStream bstream((void *) gameInfo.data, gameInfo.dataSize);
   char buf[ 256 ];
   UInt8 kind;
   Int32 value;
   Int32 unused;
   Int32 count;

   bstream.read(4, buf);
   buf[ 4 ] = 0;
   if(strcmp(buf, ssGameTag) != 0)
      return 2;
   bstream.readString(buf);
   strncpy(rec.hostName, buf, 0x16);
   bstream.readString(buf);
   strncpy(rec.name, buf, 0x16);
   strncpy(rec.address, gameInfo.address, 0x28);
   rec.version = gameInfo.ping;
   rec.hasInfo = strcmp(rec.hostName, ssGameVersion) == 0;
   if(!rec.hasInfo)
      return 1;
   bstream.read(&unused);
   bstream.readString(buf);
   strncpy(rec.missionName, buf, 0x16);
   bstream.read(&value);
   rec.serverFlags = value;
   bstream.read(&value);
   rec.cpuClass = value;
   bstream.read(&kind);
   rec.gameType = kind == 2 ? 2 : 1;
   bstream.read(&value);
   rec.spawnLimit = value;
   bstream.read(&value);
   rec.fragLimit = value;
   bstream.read(&value);
   rec.timeLimit = value;
   bstream.read(&value);
   rec.maxPlayers = value;
   bstream.read(&value);
   rec.maxTechLevel = value;
   bstream.read(&value);
   rec.maxCombatValue = value;
   bstream.read(&value);
   rec.maxMass = value;
   bstream.read(&value);
   rec.playerCount = value;
   bstream.read(&count);
   for(Int32 i = 0; i < count; i++)
   {
      GameInfo::PlayerInfo player;
      bstream.readString(buf);
      strncpy(player.name, buf, 0x17);
      UInt8 mask;
      bstream.read(&mask);
      player.mask = mask;
      bstream.read(&player.vehicle);
      // stable build: the player rows end where the packet does (a stock server's count always fits in it); a row
      // the packet did not hold whole is not stored
      if(!bstream.isValid())
         break;
#line 1237
      rec.players.push_back(player);
   }
   return 0;
}

// A game-info answer: the record read out of the packet is added to the Join screen's list unless the packet was
// not the original game's.
//@WRITTEN 0x00460fc8 ESCSDelegate::gotGameInfo
void ESCSDelegate::gotGameInfo(const Net::CSDelegate::GameInfo &gameInfo)
{
   SimGui::JoinDelegate *join = static_cast<SimGui::JoinDelegate *>(manager->findObject(JoinDelegateId));
   if(join)
   {
      GameInfo rec;
      if(readServerInfoResponse(gameInfo, rec) < 2)
         join->addServerToAddressBook(&rec);
   }
}

// The game-info answer: one packet, the payload through writeServerInfoResponse.
//@WRITTEN 0x004610f8 ESCSDelegate::getGameInfo
int ESCSDelegate::getGameInfo(Net::CSDelegate::GameInfo &gameInfo, int maxDataSize, int dataLeftToRead)
{
   BitStream bstream(gameInfo.data, maxDataSize);
   writeServerInfoResponse(bstream, gameInfo.data);
   gameInfo.dataSize = bstream.getBytePtr() - gameInfo.data;
   return 0;
}

// A ping answer: the game type byte and the tag must be the original game's; the record is built from the ping packet (the
// ping, the player count and cap, the flags, the version text and the host name), the game-info query follows when the version matches,
// and the Join screen adds the row.
//@WRITTEN 0x0046116c ESCSDelegate::gotPingInfo
void ESCSDelegate::gotPingInfo(const PingInfo &pingInfo)
{
   if(pingInfo.gameType != 0xfd)
      return;
   const char *name = pingInfo.name;
   if(memcmp(name, ssGameTag, 4) != 0)
      return;
   GameInfo rec;
   memcpy(rec.hostName, name + 5, 10);
   rec.hostName[ 10 ] = 0;
   memcpy(rec.name, name + 15, 0x11);
   strcpy(rec.address, pingInfo.address);
   rec.version = pingInfo.ping;
   rec.playerCount = pingInfo.playerCount;
   rec.maxPlayers = pingInfo.maxPlayers;
   rec.serverFlags = (UInt8) name[ 4 ];
   rec.pingOnly = true;
   if(strcmp(rec.hostName, ssGameVersion) == 0)
   {
      pushGameInfoRequest(pingInfo.address, pingInfo.ping);
      rec.hasInfo = true;
   }
   else
      rec.hasInfo = false;
   SimGui::JoinDelegate *join = static_cast<SimGui::JoinDelegate *>(manager->findObject(JoinDelegateId));
   if(join)
      join->addServerToAddressBook(&rec);
}

// The ping answer: the game-type byte 0xfd, the player count and cap, one flag byte (bit 0 password, 1 dedicated,
// 2 drop-in allowed, 3 mission started, 4 dynamix, 5 wonnet), then the tag, the version and the first sixteen letters of the host name.
//@WRITTEN 0x0046136c ESCSDelegate::getPingInfo
void ESCSDelegate::getPingInfo(PingInfo &pingInfo)
{
   char *name = pingInfo.name;
   pingInfo.gameType = 0xfd;
   pingInfo.maxPlayers = gServerSettings.maxPlayers;
   pingInfo.playerCount = playerManager->playerReps.size();
   name[ 4 ] = 0;
   const char *password = Console->getVariable("$server::Password");
   name[ 4 ] |= *password ? 1 : 0;
   name[ 4 ] |= Console->getBoolVariable("$server::Dedicated", false) ? 2 : 0;
   name[ 4 ] |= gServerSettings.dropInAllowed ? 4 : 0;
   name[ 4 ] |= playerManager->missionStarted ? 8 : 0;
   name[ 4 ] |= Console->getBoolVariable("$server::dynamix", false) ? 0x10 : 0;
   name[ 4 ] |= Console->getBoolVariable("$server::wonnet", false) ? 0x20 : 0;
   memcpy(name, ssGameTag, 4);
   memcpy(name + 5, ssGameVersion, 10);
   const char *host = Console->getVariable("$server::HostName");
   if(strlen(host) >= 0x11)
      memcpy(name + 15, host, 0x10);
   else
      strcpy(name + 15, host);
   pingInfo.name[ 31 ] = 0;
}

// The first packet of a master list carries the master's version text: a newer major or minor than this game's
// ("V %d.%d") posts the "newer version" notice, and a text of ten or more letters posts the master's message of the day (the text
// after the first ten letters and the blanks that follow them, headed by the master's name).
//@WRITTEN 0x004614b0 ESCSDelegate::gotMasterServer
void ESCSDelegate::gotMasterServer(const char *address, const char *name, const char *motd, bool firstPacket)
{
   if(firstPacket && SimGame::get()->getManager(SimGame::SERVER) != manager && motd)
   {
      int major;
      int minor;
      int masterMajor;
      int masterMinor;
      if(sscanf(ssGameVersion, g_ssVersionFormat, &major, &minor) == 2)
      {
         if(sscanf(motd, g_ssVersionFormat, &masterMajor, &masterMinor) == 2)
         {
            if(masterMajor > major || masterMajor == major && masterMinor > minor)
               playerManager->postChatTextEvent(SimTagDictionary::getString(IDSTR_NEWER_VER_OF_STARSIEGE));
         }
         if(strlen(motd) >= 10)
         {
            char buf[ 512 ];
            if(!name)
            {
               SimManager *m = manager;
               name = SimTagDictionary::getString(m, IDSTR_UNKNOWN);
            }
            sprintf(buf, SimTagDictionary::getString(manager, IDSTR_MASTER_MOTD), name);
            int used = strlen(buf);
            const char *text = motd + 10;
            while(*text && isspace(*text))
               text++;
            if(*text)
            {
               strncat(buf + used, text, sizeof( buf ) - 1 - used);
               buf[ sizeof( buf ) - 1 ] = 0;
               playerManager->postChatTextEvent(buf);
            }
         }
      }
   }
}

// stable build: kick's and ban's reason comes from a script and may be any length; it went whole into a 512-byte
// sprintf.  This copies at most what leaves room in 512 bytes for the message format (its text, and 16 for the
// %d of minutes) and at most outSize - 1, so the sprintf cannot run past its buffer.  A reason that fitted is unchanged.
static const char *boundedReason(const char *format, const char *reason, char *out, int outSize)
{
   int room = 512 - 1 - 16 - (format ? int(strlen(format)) : 0);
   if(room > outSize - 1)
      room = outSize - 1;
   if(room < 0)
      room = 0;
   strncpy(out, reason ? reason : "", room);
   out[room] = 0;
   return out;
}

#line 1369
// The server's kick: the player's stream is told why in the "kicked" text (the reason, or "none given"), the
// player is removed and the stream dies.  A client prints "Not Server".
//@WRITTEN 0x00461610 ESCSDelegate::kick
void ESCSDelegate::kick(int playerId, const char *reason)
{
   if(isServer)
   {
      SimObject *obj = manager->findObject(playerId);
      Net::PacketStream *pstream;
      if((pstream = dynamic_cast<Net::PacketStream *>(obj)) != NULL)
      {
         char buf[ 512 ];
         char reasonText[ 256 ];
         // stable build : this player's removal is already under way (a kick from player::onRemove): the outer
         // call hangs up
         if(playerRemovalUnderWay(playerId))
         {
            Console->printf("kick: player %d is already being removed", playerId);
            return;
         }
         removePlayerMarked(playerManager, playerId);
#line 1382
         if(!reason || !*reason)
            reason = SimTagDictionary::getString(IDSTR_NONE_GIVEN);
         // stable build: the reason (any length from a script) is cut so the message fits buf
         const char *format = SimTagDictionary::getString(IDSTR_KICKED_MESG);
         sprintf(buf, format, boundedReason(format, reason, reasonText, sizeof(reasonText)));
#line 1385
         pstream->getVC()->disconnect((BYTE *) buf, strlen(buf) + 1);
         // stable build: the stream's id goes back to the pool, as CSDelegate::onConnectionDropped does; a
         // disconnect from this side deletes the VC with no session callback, so retail 1.000 (0x46009C) never freed it.
         managerIdGenerator.free(pstream->getId());
#line 1386
         pstream->connectionDied();
         pstream->deleteObject();
      }
   }
   else
      Console->printf(SimTagDictionary::getString(IDSTR_NOT_SERVER));
}

// The server's ban: kick's disconnect with the player's transport address added to the timed string table for
// `minutes` minutes (the table onConnectionRequested consults).  A negative duration does nothing at all; a client prints "Not Server".
//@WRITTEN 0x004616f4 ESCSDelegate::banPlayer
void ESCSDelegate::banPlayer(int playerId, int minutes, const char *reason)
{
   if(minutes >= 0)
   {
      if(isServer)
      {
         SimObject *obj = manager->findObject(playerId);
         Net::PacketStream *pstream;
         if((pstream = dynamic_cast<Net::PacketStream *>(obj)) != NULL)
         {
            char buf[ 512 ];
            char reasonText[ 256 ];
            // stable build : a ban from player::onRemove of the player being removed records the ban only;
            // the outer call hangs up
            bool removing = playerRemovalUnderWay(playerId);
            if(!removing)
               removePlayerMarked(playerManager, playerId);
            if(pstream->getVC() == NULL)   // not reached by the paths above; a dead stream has no address to ban
               return;
            const char *format = SimTagDictionary::getString(IDSTR_BANNED_MSG);
            // stable build: the reason (any length from a script) is cut so the message fits buf
            sprintf(buf, format, minutes, boundedReason(format,
                    reason && *reason ? reason : SimTagDictionary::getString(IDSTR_NONE_GIVEN), reasonText, sizeof(reasonText)));
#line 1411
            // stable build: the ban clock (wall clock while bans are kept in banlist.txt) and the file
            if(banPersistOn(manager))
            {
               // the wall-clock expiry as an integer; a ban past the 32-bit clock ends at its last second
               long nowWall = long(time(NULL));
               double seconds = double(minutes) * 60.0;
               banAddWall(pstream->getVC()->getAddressString(),
                          seconds >= double(LONG_MAX - nowWall) ? LONG_MAX : nowWall + long(seconds));
            }
            else
               addTimedString(pstream->getVC()->getAddressString(), float(minutes * 60) + manager->getCurrentTime());
            banSave(manager);
            if(removing)
               return;
#line 1412
            pstream->getVC()->disconnect((BYTE *) buf, strlen(buf) + 1);
            managerIdGenerator.free(pstream->getId());   // stable build: as kick (retail 1.000 0x460180 kept it)
#line 1413
            pstream->connectionDied();
            pstream->deleteObject();
         }
      }
      else
         Console->printf(SimTagDictionary::getString(IDSTR_NOT_SERVER));
   }
}

// Adds a copy of the name to the timed string table with the time it lapses.
//@WRITTEN 0x0046182c addTimedString
void addTimedString(const char *name, float expiry)
{
   char *copy = timedStringCopy(name);
   SSTimedString entry;
   entry.name = copy;
   entry.expiry = expiry;
   entry.expiryWall = 0;   // stable build: set by banAddWall for a ban kept in banlist.txt
#line 1430
   gSsTimedStrings.push_back(entry);
}

//@WRITTEN 0x004618c4 expireTimedStringEntries
void expireTimedStringEntries(float now)
{
   for(int i = gSsTimedStrings.size() - 1; i >= 0; i--)
   {
      if(gSsTimedStrings[i].expiry > now)
         continue;
      delete[] gSsTimedStrings[i].name;
      gSsTimedStrings.erase(i);
   }
}

//@WRITTEN 0x0046193c lookupNamedCodeNoCase
bool lookupNamedCodeNoCase(const char *name, float *expiry)
{
   for(int i = 0; i < gSsTimedStrings.size(); i++)
      if(!stricmp(gSsTimedStrings[i].name, name))
      {
         *expiry = gSsTimedStrings[i].expiry;
         return true;
      }
   return false;
}

// Whether the delegate carries a transport of that name (the join screen asks "IP" and "IPX").
//@WRITTEN 0x00461980 findEntryIndexByName
bool ESCSDelegate::hasTransportNamed(const char *name)
{
   for(int i = 0; i < transportList.size(); i++)
      if(!strcmp(name, transportList[i]->getName()))
         return true;
   return false;
}

// Activates the named transport on `port` (CSDelegate::activate); a failure is reported on the console with the
// delegate's role, the transport, the port and the outcome.  The host screen calls it for "IP" and "IPX".
//@WRITTEN 0x004619c8 tryConnectWithErrorReport
bool ESCSDelegate::activateTransport(const char *name, int port)
{
   bool ok = activate(name, port) != NULL;
   if(!ok)
      Console->printf(SimTagDictionary::getString(IDSTR_SESSION_OPEN),
                      SimTagDictionary::getString(isServer ? IDSTR_LWRCASE_SERVER : IDSTR_LWRCASE_CLIENT), name, port,
                      SimTagDictionary::getString(ok ? IDSTR_OKAY : IDSTR_ERROR));
   return ok;
}

//@ 0x00461a34
bool ESCSDelegate::stubFalseAfterActivate()
{
   return false;
}

//@ 0x00461a38
bool ESCSDelegate::stubFalseMiddle()
{
   return false;
}

//@ 0x00461a3c
bool ESCSDelegate::stubFalseLast()
{
   return false;
}

// A ping that timed out: if the address is one of the first three master servers ($Inet::Master1..3) the master is
// reported as not answering and the next configured master is polled (or the end of the list is reported after the third).
//@WRITTEN 0x00461a40 ESCSDelegate::serverPingTimeout
void ESCSDelegate::serverPingTimeout(const char *address)
{
   // stable build: JoinDelegate::pollMasterServers now queries every $Inet::Master1..127 at once (memstar 8099260),
   // so the retail failover of this function (on a master's timeout, query the next non-empty master among 1..3) would send a
   // second query to a master already asked.  memstar's patchOutIncrementalQueryRetry1/2 (1.004 0x53B16C / 0x53B172) lie
   // inside the 1.004 poll function (1.004 0x53B118 = 1.003 0x538c20), are commented out in
   // ExeFixes.cpp and bypassed by its hook at 0x53B174; this failover is where this build would double-query.  Only the
   // "no response" notice remains, for all 127 entries, and the end-of-list notice when no later master is set.
   for(int i = 1; i < 128; i++)
#line 1504
   {
      char var[ 256 ];
      char resolved[ 256 ];
      sprintf(var, "$Inet::Master%d", i);
      const char *master = Console->getVariable(var);
      if(translateAddress(master, resolved, 0) && !strcmp(address, resolved))
      {
         Console->printf(SimTagDictionary::getString(IDSTR_MASTER_SERVER_NOT_RESPOND), i, master);
         bool later = false;
         for(int j = i + 1; j < 128 && !later; j++)
#line 1513
         {
            sprintf(var, "$Inet::Master%d", j);
            const char *next = Console->getVariable(var);
            later = next && *next;
#line 1526
         }
         if(!later)
            Console->printf(SimTagDictionary::getString(IDSTR_END_MASTER_LIST));
#line 1528
      }
   }
}

//@WRITTEN 0x00461b78 ESCSDelegate::~ESCSDelegate
ESCSDelegate::~ESCSDelegate()
{
   if(isServer)
      gServerCSDelegate = 0;
   else
      gClientCSDelegate = 0;
}
