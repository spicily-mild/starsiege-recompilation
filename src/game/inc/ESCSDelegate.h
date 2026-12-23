#ifndef _H_ESCSDELEGATE
#define _H_ESCSDELEGATE

// ESCSDelegate -- the original client/server delegate. RTTI descriptor, sizeof 0x1e8, base
// Net::CSDelegate (flags 0x3), 44 vtable slots (dtor at slot 7, getClass at slot 5).
// FearCSDelegate.h derives the Tribes-only remainder from it.

#include "netCSDelegate.h"
#include "PlayerManager.h"
#include <tVector.h>
#include <string.h>

class BitStream;

class DLLAPI ESCSDelegate : public Net::CSDelegate
{
private:
   typedef Net::CSDelegate Parent;
   PlayerManager *playerManager;
   // The transport address simConnect dialled (copied on a successful connect,
   // compared by the drop handler and zeroed by simDisconnect).
   // The buffer is 0x100 bytes and the copy is unbounded.
   char mConnectAddress[256];
   // overrideNetPrefsForLoopback stashes the live packet prefs here, restoreNetPrefs
   // puts them back.
   bool mNetPrefsOverridden;
   int  mSavedPacketRate;
   int  mSavedPacketSize;

  protected:
   // passes this DWORD to the CPU table selector, which writes the CPU class column.
   // The game-info reply writer (ESCSDelegate.cpp) sends its low word as the packet version.
   union {
      int mDetectedCpuClass;      // BC5 32-bit int (sizeof ESCSDelegate 0x1e8)
      UInt16 mPacketVersion;      // the packet-version view of the same storage
   };
   bool onAdd();

public:
   // A server as the Join screen lists it (0xb8 bytes): built from the game-info reply (readServerInfoResponse) and kept
   // by GuiServerList (Vector<ESCSDelegate::GameInfo *>, type descriptor) and JoinDelegate.  It hides
   // Net::CSDelegate::GameInfo (the raw packet) inside the class, so the overrides below name the base's by its full name.
   struct GameInfo
   {
      struct PlayerInfo                              // 0x1c bytes; the player list's rows
      {
         char   name[ 23 ];
         UInt8  mask;                                // the team mask, printed through maskToTagString
         Int32  vehicle;                             // the vehicle definition id
      };

      char   hostName[ 23 ];                       // "GameInfo::HostName"
      char   name[ 23 ];                           // the name the address book keeps
      char   address[ 41 ];                        // the transport address
      Int32  version;                                // buildServerListEntryRecord stores 99999 here
      bool   responded;                              // ctor 1; clear on an address-book row nobody has answered yet (the status shows "???", connecting reports the server closed)
      bool   pingOnly;                               // built from a ping answer alone (gotPingInfo), the game-info query still pending
      bool   favorite;                               // the address book's favourite mark (AddressBook::Entry::flag)
      bool   pinged;                                 // set once a ping has been queued
      bool   pingTimedOut;                           // set when the ping queue drains with the row still pinged: no answer came
      char   missionName[ 23 ];
      Int32  cpuClass;                               // the server's mDetectedCpuClass (writeServerInfoResponse, 2nd dword)
      bool   hasInfo;
      Int32  serverFlags;                            // getPingInfo bits: 0 password, 1 dedicated, 2 drop-in, 3 mission started, 4 dynamix, 5 wonnet; the top byte is the version number ("GameInfo::Version")
      UInt8  gameType;                               // 2 = team play, 1 = deathmatch (tags 0x1fc35 / 0x1fc34)
      Int32  spawnLimit;                             // "GameInfo::SpawnLimit"
      Int32  fragLimit;                              // "GameInfo::FragLimit"
      Int32  timeLimit;                              // "GameInfo::TimeLimit" (the mission minutes)
      Int32  maxPlayers, playerCount, maxTechLevel, maxCombatValue, maxMass;   // the server's caps and head count, read in writeServerInfoResponse order (playerCount last)
      Vector<PlayerInfo> players;

      GameInfo() : players( 5 )
      {
         responded = true;
         pingOnly = false;
         favorite = false;
         pinged = false;
         pingTimedOut = false;
         memset( hostName, 0, 0x16 );
         memset( name, 0, 0x16 );
         memset( missionName, 0, 0x16 );
         memset( address, 0, 0x16 );
         version = 0;
         cpuClass = 0;
         hasInfo = false;
         serverFlags = 0;
         gameType = 0;
         spawnLimit = 0;
         fragLimit = 0;
         timeLimit = 0;
         maxPlayers = 0;
         playerCount = 0;
         maxTechLevel = 0;
         maxCombatValue = 0;
         maxMass = 0;
      }

      bool isPassworded() const { return hasInfo ? ( serverFlags & 1 ) != 0 : false; }
      bool isDedicated() const { return hasInfo ? ( serverFlags & 2 ) != 0 : false; }
      bool allowsDropIn() const { return hasInfo ? ( serverFlags & 4 ) != 0 : false; }
      bool isMissionStarted() const { return hasInfo ? ( serverFlags & 8 ) != 0 : false; }
      bool isDynamix() const { return hasInfo ? ( serverFlags & 0x10 ) != 0 : false; }
      bool isWonnet() const { return hasInfo ? ( serverFlags & 0x20 ) != 0 : false; }
      // The version number in the flags' top byte.  The local is the original form: compareServerListEntries makes one
      // record per call (b's second one is homed in the frame and reloaded); `return ( serverFlags >> 24 ) & 0xff;` folds into its caller.
      Int32 getVersionNumber() const { Int32 ver = ( serverFlags >> 24 ) & 0xff; return ver; }
   };

   ESCSDelegate() { mNetPrefsOverridden = false; }   // original create sets; onAdd clears mConnectAddress
   ~ESCSDelegate();

   void onConnectionRequested(DNet::VC *vc, BYTE *data, int datalen);
   void onConnectionRejected(DNet::VC *vc, BYTE *data, int datalen);
   bool processArguments(int argc, const char **argv);
#if STARSIEGE_VERSION >= 1004
   Net::PacketStreamClient *addStreamClients(Net::PacketStream *ps);
#else
   void addStreamClients(Net::PacketStream *ps);
#endif
   void simDisconnect();
   bool simConnect(const char *transportAddress);
   void overrideNetPrefsForLoopback();
   void restoreNetPrefs();

   // The connect-time virtuals are in src/game/code/ESCSDelegate.cpp; the accept
   // reply writer is its helper.
#if STARSIEGE_VERSION >= 1004
   void ssBuildConnectPacket(DNet::VC *vc, int clientVersion);
#else
   void ssBuildConnectPacket(DNet::VC *vc);
#endif
   bool hasTransportNamed(const char *name);
   // ESCSDelegate's server-info reply: the answering server's record out of the game-info packet, and the
   // payload a querying client or master receives.  The virtuals getPingInfo .. gotGameInfo below are
   // their callers (ESCSDelegate.cpp).
   int readServerInfoResponse(const Net::CSDelegate::GameInfo &gameInfo, GameInfo &rec);
   void writeServerInfoResponse(BitStream &bstream, UInt8 *packetStart);
   bool activateTransport(const char *name, int port);
   // The host screen's two transports (HostDelegate::setupWaitRoomCallbacks): the port is the inline's
   // by-value parameter there, bound from the console read with no scratch request of its own.
   bool activateUDP(int port) { return activateTransport("IP", port); }
   bool activateIPX(int port) { return activateTransport("IPX", port); }
   // Three functions after activateTransport that return false and that nothing refers to.
   // The names are ours.
   bool stubFalseAfterActivate();
   bool stubFalseMiddle();
   bool stubFalseLast();
   void onGameInfoPacket(const char *transportAddress, BYTE *data, int datalen);
   void onGhostAlwaysDone(Net::PacketStream *ps);

   bool playDemo(const char *fileName);
   void onConnectionAccepted(DNet::VC *vc, BYTE *data, int datalen);
   void onConnectionDropped(DNet::VC *vc, BYTE *data, int datalen, bool timeout);
   void onConnectionError(Net::PacketStream *ps, const char *msg);

   void kick(int playerId, const char *reason);
   void banPlayer(int playerId, int minutes, const char *reason);

   void getPingInfo(PingInfo &pingInfo);
   int getGameInfo(Net::CSDelegate::GameInfo &gameInfo, int maxDataSize, int dataLeftToRead);
   void gotPingInfo(const PingInfo &pingInfo);
   void gotGameInfo(const Net::CSDelegate::GameInfo &gameInfo);
   void gotMasterServer(const char *address, const char *name, const char *motd, bool firstPacket);
   void serverPingTimeout(const char *address);

   DECLARE_PERSISTENT(ESCSDelegate);
};

// The one delegate each world has, (client and server): set by onAdd, cleared by the destructor.
extern ESCSDelegate *gClientCSDelegate;
extern ESCSDelegate *gServerCSDelegate;

// The server's timed string table (the ban list), ESCSDelegate.cpp's gSsTimedStrings: eight-byte entries
// { owned name, expiry time }.  Named here by the typedef alone, so every unit that includes this header and does not
// use the table emits Vector<SSTimedString>, and the original image keeps main's copy.
struct SSTimedString
{
   char  *name;
   float  expiry;
   long   expiryWall;   // stable build: the wall-clock expiry (seconds since 1970) kept exactly for banlist.txt; 0 = none
#line 180
};
typedef Vector<SSTimedString> SSTimedStringList;

#endif
