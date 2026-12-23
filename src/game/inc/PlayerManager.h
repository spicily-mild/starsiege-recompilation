#ifndef _PLAYERMANAGER_H_
#define _PLAYERMANAGER_H_

#include "fearDcl.h"
#include "sim.h"

class Player;
namespace AI{
   class Object;
}


namespace Net
{
class GhostManager;
class EventManager;
class PacketStream;
};

class PlayerPacketStreamClient;

// The original per-player record (inc/ssPlayerRep.h).  Only pointers to it appear in this header, so
// a declaration is enough here; ssPlayerRep.h includes this header for the ScoreRowInfo its score
// cells are.
struct PlayerRep;
// The scoreboard events the client's 0x45f / 0x460 arms receive.
class ScoreColumnInfoEvent;
class ScoreRowInfoEvent;
class PlayerReadyEvent;
class SimCameraEasyEvent;
class SimCameraOrbitEvent;

// The unit freeArrayOfArrays operates on: a count, an array of owned char*, and a third int cleared
// alongside them.  12 bytes in the original image, and it appears both per player (the score cells)
// and four times on the manager itself (a stride-12 array).  Declared ahead of the prefix because
// the prefix holds four of them.
//
// It is NOT a Vector<char*>: a Vector is 16 bytes and keeps its array, while this keeps
// it and has no block size.  The two live side by side in the same object -- the column
// Headers are Vectors, the column cells are these -- so telling them apart matters.
class ScoreRowInfo
{
public:
   int    count;
   char **strings;    // each element owned and delete[]'d
   int    version;     // row version assigned when a cell changes

   // the element ctor the original PlayerManager ctor hands vector_new_ldtc_ for the four score rows:
   // stores 0 to each of its three words.  Without it a fresh manager's rows hold heap garbage and the
   // first clear() delete[]s it.
   ScoreRowInfo() { strings = 0; version = 0; count = 0; }   // the original element ctor's store order: +4, +8, +0

   // The destructor frees the cells through freeArrayOfArrays; the manager's destructor reaches it
   // through vector_delete_ldtc_.  The type descriptor names the struct
   // ScoreRowInfo and lists no base class: this is one struct, not a base and a derived one.
   ~ScoreRowInfo() { clear(); }

   void clear();
   void resizeTo( int n );
};

//
// SimObject is 0x4c in both images, and the original class (sizeof 0x4ec) puts every one of its own
// members after it.  The members below that the original object has are declared first, in the
// original order, and the offset check under the class proves it with the production compiler; the
// class ends at the original size (the Tribes player/team model that once followed the prefix is
// gone).  Ranges the tree still keeps elsewhere are reserved under an original name, so there is never
// a second storage for one original field:
//   the mission epoch (today ssMatchEnd.endRequests, PlayerManager.cpp) and the latches
//       (ssMatchEnd.ended; the ready gate, today ssMissionClockArmed).
//   the members scoreboardColumnsBuilt and boardFrozen (the scoreboard-intake freeze).
//   a byte: the member shellLatch.
// The priority-message queue is a real member now (priorityMessages, below).
// The game-info string is a member (its global had no reader); the ranges above stay reserved until
// their storages move.
// The offset comments on the prefix are this object's own offsets.
class PlayerManager : public SimObject
{
   typedef SimObject Parent;

public:

   // FOUR, a literal in the original code (a compare against 4 in freeScoreboardTables), NOT MaxTeams+1.
   // The class record's member has type descriptor 'ScoreRowInfo[4]', 4 x 12 bytes: the literal and the
   // stride, read from the type record.
   enum { TeamScoreCellTables = 4 };

   //=======================================================================================
   // The original prefix.  Order is the original ctor's.
   //=======================================================================================
   // The mission state, named.  missionEpoch is the mission epoch: endMission bumps it on every call
   // and scheduleNextRoundTimer bumps it per arm; the clock's timer payloads carry it in their high 16
   // bits.  endLatch is endMission's one-shot latch (advanceMissionCyclingStage clears it).  missionStarted
   // is the mission-started latch: invokeOnMissionStart sets it on every call,
   // handleTargetedVehicleEvent's ready gate tests it, startMission clears it.
   Int32           missionEpoch;
   UInt8           endLatch;
   bool            missionStarted;
   char            reserved[ 6 ];                 // never read
   // THE GAME-INFO string.  storeManagerString strncpy's 0x3ff into it with the NUL after the last
   // character and posts it per rep as GameInfoEvent 0x46f; onPlayerAdd sends it to a joiner;
   // loadWaitRoomIfClient hands its address to WaitRoomDelegate::load.  The ctor clears byte 0.  The
   // free global gSSGameInfo that stood for it (esBasePlugin.cpp) had no reader and is gone.
   char            gameInfo[ 1024 ];
   // The CD audio track cycle. Vector<int>, NOT Vector<Int32> (= Vector<long>): the resize the 0x471
   // arm calls is the Vector<int> instance, a different template instance from Vector<long>'s.
   Vector<int>     cdTrackCycle;
   // THE REPS.  Filled in add order by onPlayerAdd's push (the client's 0x44d arm too) and emptied by
   // onPlayerRemove's erase.  The original manager has no AI players.
   Vector<PlayerRep *> playerReps;
   // Two vectors of owned column-header strings -- team and player -- each with the count
   // mirrored into a plain int beside it, exactly as the original object keeps it. The mirror is
   // not redundant book-keeping in the original: buildScoreboardColumns writes it once after the
   // build loop and every consumer reads the mirror, not the vector. Reproduced rather than
   // collapsed, because a consumer that reads a stale mirror is a behaviour, not a bug to fix.
   int             teamColumnCount;                      // mirrors teamColumnHeaders.size()
   Vector<char *>  teamColumnHeaders;
   int             playerColumnCount;                    // mirrors playerColumnHeaders.size()
   Vector<char *>  playerColumnHeaders;
   int             scoreboardVersion;                   // the board version
   bool            scoreboardColumnsBuilt;               // set by resizeScoreboardArrays, clear from the ctor
   UInt8           boardFrozen;                          // the scoreboard-intake freeze: set by returnToShellScreen, cleared by the unfreeze and freeScoreboardTables, tested by the 0x45f / 0x460 arms and requestScoreInfo
   ScoreRowInfo    teamScoreCells[TeamScoreCellTables];
   bool            shellLatch;                           // set to 1 by the ctor and by returnToShellScreen; WaitRoomDelegate::onNewContentControl hands it to the tab
   // THE priority-MESSAGE queue.  Owned new[]'d strings: ServerPriorityMessageEvent's arm appends a copy
   // and calls showPriorityMessage, which shows [0] in dialog 0x1adbc / 0x1adbd and
   // re-posts a 0x401 subtype 8 timer while the queue is non-empty; popFrontOwnedArray frees and removes [0].  The ctor
   // builds it with block size 5 (Vector<void*>::Vector(short)); the dtor drains it first.
   VectorPtr<char *> priorityMessages;
   //=======================================================================================

   //---------------------------------------------------------------------------------------
   // The rep vector.
   //---------------------------------------------------------------------------------------
   // findEntryById: the rep whose id is `id`, NULL for id 0 (tested before the manager is read) or no
   // match.
   PlayerRep *findEntryById( Int32 id );
   // findEntryByVehicle: the rep whose vehicle is `vehicle`, NULL for a null vehicle or no match.  The
   // vehicle member is populated by the spawn.
   PlayerRep *findEntryByVehicle( SimObject *vehicle );
   // postMissionStatusMessage: one death booked on the victim's rep (deaths and the spawn counter), the kill or the
   // friendly-fire penalty on the killer's, then the frag-limit and spawn-limit end conditions.  Called once per death by the part-
   // destruction walk and by notifyPlayerRemoved.
   void postMissionStatusMessage( Int32 killerId, Int32 victimId );
   // the first rep whose vehicle is the deleted object gets its vehicle cleared.  The spawn registers
   // the notice (deleteNotify).
   void onDeleteNotify( SimObject *object );
   // notifyAllPlayersMissionEnd: a MissionEndNotifyEvent( rep id, msg ) per rep.
   void notifyAllPlayersMissionEnd( const char *msg );
   // storeManagerString: stores the game-info string; on the server manager a GameInfoEvent (0x46f) per
   // rep, elsewhere loadWaitRoomIfClient.  setGameInfo's arm.
   void storeManagerString( const char *info );
   // printPlayerList: "Id Name Team Kills Deaths Ping", then one row per rep.  The
   // players / playerList console arm.
   void printPlayerList();

   // The client's wait-room refreshes: find "simCanvas", cast its delegate to SimGui::WaitRoomDelegate, then refresh;
   // a server returns early, and the delegate calls do nothing when another screen is active.
   void populateWaitRoomForClient( Int32 clientId );
   void refreshWaitRoomForAddedPlayer( Int32 clientId );  // original C++ spelling unknown
   void removeWaitRoomEntryForClient( Int32 clientId );
   void clearWaitRoomIfClient();
   void loadWaitRoomIfClient();
   void forceReturnToShell( Int32 clientId, Int32 code ); // client: back to the wait room, then updatePlayerListEntry

   void saveMapViewAndFlush( Point2F offset );

   // The priority-message queue (see priorityMessages).
   void appendCopiedStringToVector( const char *text );
   void popFrontOwnedArray();
   void showPriorityMessage();
   void showNextPriorityMessage();
   // The client's scoreboard receive halves (the 0x45f / 0x460 arms of processEvent).
   void resizeScoreboardArrays( const ScoreColumnInfoEvent *ev );
   void copyScoreboardNamesForEvent( const ScoreRowInfoEvent *ev );
   void updateScoreBoard();
   void sendUpdatedScoreboardRows( Int32 id );
   void requestScoreInfo( Int32 requestKind );

   void freeScoreboardTables();
   void destroyObjectArrayOfArrays();
   void buildScoreboardColumns();
   void sendScoreboardColumns( int destId );
   void scheduleNextRoundTimer();
   void returnToShellScreen();
   void handleTargetedVehicleEvent( const PlayerReadyEvent *event );

   void clearAllPlayerScoreFields();

   // A joining player's name, made unique against the players already here ("bob", "bob2", ...).
   void makeDefaultPlayerName( const char *name, char *out );
   void sendPlayerInfo( const char *name, const char *squad, Int32 team );
   PlayerRep *findEntryByName( const char *name );

   // The server half of event type 0x471.  Returns false when this manager is not the
   // server's, which is the guard the original handler opens with.

   PlayerManager();
   ~PlayerManager();

   // The manager's PlayerManager (PlayerManagerId), found and cast.
   static PlayerManager *get( SimManager *manager );

   void onPlayerRemove( Int32 id );
   void postPlayerSelectVehicleEventFromDepot( const void *blob, long len );
   void startMission();
   void postSequencedEvent( float delay );                // member ownership inferred from typed receiver
   void postSuicideEvent();                               // reads only SimObject::manager
   void postChatTextEvent( const char *text );
   void clientRefreshWaitRoomVehiclePanel( Int32 clientId );
   void endMission();
   void advanceMissionCyclingStage();
   void storeSecondaryManagerString( const char *text, UInt8 teamMask, Int32 targetId, bool skipLocal );
   UInt8 chooseTeamForNewPlayer( UInt8 requested );
   bool broadcastCameraEasyEvent( const SimCameraEasyEvent *event );
   bool broadcastCameraOrbitEvent( const SimCameraOrbitEvent *event );
   bool processEvent(const SimEvent *event);
   // The original overrides.  onAdd: on the server manager, two
   // far-future 0x401 subtype 5 / 6 timers to itself and buildScoreboardColumns. onRemove
   // on the server manager the mission-start byte is cleared, then
   // freeScoreboardTables and SimObject::onRemove.
   bool onAdd();
   void onRemove();
   void broadcastPlayerInfoToAll( PlayerRep *rep );          // a PlayerInfoEvent carrying rep's name, squad and team mask to every rep
   // a bare override that answers false to every query and does not reach SimObject::processQuery.
   bool processQuery(SimQuery *) { return false; }

   // ESCSDelegate::onConnectionError's roster walk (the index copied, the array base through a register: this
   // inline over Vector::operator[]).
   PlayerRep *getPlayerRep( int index ) { return playerReps[ index ]; }
   int getNumPlayers() { return playerReps.size(); }   // WaitRoomDelegate::onMessage's END GAME test
   // ESBasePlugin::consoleCallback's rep walks (setDropPodParams: the lookup's result homed after get()'s own records and
   // re-read for the `add 0x468`: this inline's `this`).
   Vector<PlayerRep *> &getPlayerList() { return playerReps; }
};

inline PlayerManager *PlayerManager::get( SimManager *manager )
{
   return dynamic_cast<PlayerManager *>( manager->findObject(PlayerManagerId) );   // __DynamicCast SimObject -> PlayerManager, as the original inline
}


// ssChatCensor.cpp: overwrites, in place, every occurrence of each word of the console list $censor::word0,
// $censor::word1, ... (the list ends
// at the first empty variable) with the next characters of the fill string "%!#@&;*^~".  Declared here, not in a header of its own: a new
// header changes the include namespace every object's compile record binds.
void chatCensorText( char *text );

#endif
