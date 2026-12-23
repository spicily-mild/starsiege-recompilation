#include <grdFile.h>        // its default-argument literals (.dtb .dtf .sae) open the string pool
#include <ssCampaignSquadState.h>
#include <ssVehicleStats.h>
#include <ssMissionBriefState.h>
#include <playDelegate.h>
#include <dustManager.h>
#include <SimSetIterator.h>

// The vehicle definition registry, built by the newHerc/newTank console commands out of the dat
// scripts.  Declared here rather than in a header because ssVehicleDefs.cpp has none.
extern "C" Int32 ssVehicleDefCount( void );
extern "C" Int32 ssVehicleDefExists( Int32 id );
extern "C" Int32 ssVehicleAdmissible( Int32 id, Int32 *reason, const char **which );
extern "C" Int32 ssVehicleDefMaxMass( Int32 id, float *maxMass );
extern "C" Int32 ssVehicleDefAggregates( Int32 id, float *mass, float *maxMass,
                                         float *combatValue, Int32 *techLevel );
extern "C" Int32 ssVehicleDefSlots( Int32 id, SSSlotDesc *out, Int32 max );
extern "C" Int32 ssVehicleDefWeapons( Int32 id, UInt8 *out, Int32 max );
extern "C" Int32 ssVehicleDefConfigurations( Int32 id, Int32 *containee,
                                             Int32 *container, float *value, Int32 max );

extern "C" Int32 ss_weapon_fire_data( Int32 id, float *refire, Int32 *usesAmmo, Int32 *ammo,
                                      Int32 *ammoPerShot, float *energyLimit );
extern "C" Int32 ss_component_hitpoints( Int32 key, float *hits );
extern "C" Int32 ss_weapon_hitpoints( Int32 weaponId, float *hits );
extern "C" Int32 ssVehicleDefHardPointCount( Int32 id );
extern "C" Int32 ssVehicleDefHardPointPos( Int32 id, Int32 mount, float *pos );
extern "C" Int32 ss_weapon_projectile_id( Int32 weaponId, Int32 *outProjectileId );

extern "C" Int32 ssVehicleDefStats( Int32 id, float *mass, float *maxFwd, float *minVel );
extern "C" const char *ssVehicleDefModel( Int32 id );
extern "C" Int32 ssVehicleDefStats( Int32 id, float *mass, float *maxFwd, float *minVel );

#include <herc.h>
#include <scoreColumnInfoEvent.h>
#include <scoreRowInfoEvent.h>
#include <simGame.h>
#include "netGhostManager.h"
#include "FearPlayerPSC.h"
#include <ssTeamRelation.h>
#include <soundFX.h>
#include <ssPlayerRep.h>
#include <playerManagerEvents.h>
#include <playerAddEvent.h>
#include <ssPlayerRemoveEvent.h>
#include <ssActionCoordinator.h>
#include <simPreLoadManager.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssChatFlood.h>
#include "ESCSDelegate.h"
#include <ssOnAddInit.h>
#include <cdAudio.h>
#include <forceScopeHandler.h>
#include <ssConnectRequest.h>
#include <ssPlayerManagerShared.h>
class Vehicle;


#include <cameraEvents.h>
#include <ssMissionVolumes.h>
#include <ssHudManager.h>
extern "C" Int32 ssVehicleDefMountPointParentCode( Int32 id, Int32 slot, Int32 *code );

// Included by the event classes and the join handlers that used to be their own files.
#include <ssPlayerJoin.h>
#include <ssVehicleSelectIo.h>
#include <tank.h>
#if STARSIEGE_VERSION >= 1004
#include <chatScheduler.h>

inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}
#endif

static void postSmallStatusEvent( SimManager *manager, Int32 clientId );

// stable build: loads a vehicle blob a client sent and keeps it only when it holds a Vehicle (the old casts took
// any class the blob named and used it as a Vehicle).  loadPersistentFromMemory -> loadPersistentChecked
// (ssVehicleModule.cpp; retail 1.000 0x467D54) already deletes whatever is not a Vehicle or did not read cleanly and
// answers NULL, so the answer is a Vehicle or NULL and nothing is left over here (the earlier other-class branch could
// not run, and its comment that another class was left undeleted was wrong; leak review).  The skin name is
// cut to 31 characters: every client unpacks it into char nameBuf[32], so no longer name works with a stock client.
Vehicle *loadClientVehicleBlob( UInt32 size, void *blob )
{
   Persistent::Base *loaded = loadPersistentFromMemory( size, blob );
   Vehicle *vehicle = dynamic_cast<Vehicle *>( loaded );
   if( !vehicle )
      return 0;
   if( vehicle->skinName && strlen( vehicle->skinName ) > 31 )
      vehicle->skinName[ 31 ] = 0;
   return vehicle;
}
#line 81


// The server's match settings: the head of this module's data.
// The server-side writers are ESCSDelegate::onAdd and saveMapViewAndFlush.
// The reject-reason policy is FearCSDelegate::onConnectionRequested in ESCSDelegate.cpp.
UInt8 ssMissionStartFlag = 0;

// Bumped by getSimCanvas (ssPlayDelegate.cpp), tested by the subtype-13 arm.
Int32 gSsCanvasEpoch = 0;

// Initially 0 for the team switch and the mask, 1 for the drop-in pair.
ServerSettings gServerSettings =
{
   { 0 },                  // serverName
   0,                      // maxPlayers
   0,                      // spawnLimit
   0,                      // fragLimit
   0,                      // missionMinutes
   0,                      // maxTechLevel
   0.0f,                   // maxCombatValue
   0.0f,                   // maxMass
   0.0f,                   // teamCombatCap
   0.0f,                   // teamMassCap
   false,                  // teamsEnabled
   1,                      // dropInAllowed
   1,                      // allowMixedTech
   0x00,                   // allowedTeamMask
   0,                      // vehicleReserialise
   -4096.0f,               // worldBoundsX
   4096.0f                 // worldBoundsY
};


// The version-format pointer and its literal, the first one of the string pool after the headers'.
const char *g_ssVersionFormat = "V %d.%d";
bool updateVehicleStatValue( Vehicle *vehicle, float capTech, float capMass, float capCombat );

// reallocPointerArray: clear(), then the count is stored before the allocation,
// version = 0, and a new array of count null strings when count is non-zero.  resizeTo(0) leaves
// count == 0 and strings == 0, the same state clear() produces.
void ScoreRowInfo::resizeTo( int n )
{
   clear();

   count  = n;
   version = 0;

   if( count )
   {
      strings = new char *[ count ];
      for( int i = 0; i < count; i++ )
         strings[i] = NULL;
   }
}


// The scoreboard column model: freeArrayOfArrays is ScoreRowInfo::clear,
// reallocPointerArray is ScoreRowInfo::resizeTo, then freeScoreboardTables and
// buildScoreboardColumns.  clearAllPlayerScoreFields is not here: it clears two
// per-client integers that this model does not contain.

// freeArrayOfArrays: deletes each string and the array.  The guard is on the array,
// not the count, and the three fields are cleared only inside it, so a ScoreRowInfo with a null
// array keeps whatever count it had.
void ScoreRowInfo::clear()
{
   if( !strings )
      return;

   for( int i = 0; i < count; i++ )
      delete [] strings[i];

   delete [] strings;

   strings = NULL;
   count   = 0;
   version  = 0;
}


//---------------------------------------------------------------

// The constructor stores the prefix's scalars after the member constructors have run.  The column counts
// must be stored:
// without them a manager's column counts are heap garbage until a script runs serverInitScoreBoard.
// Server or client is decided by the SimManager the PlayerManager was added to
// ( manager == SimGame::get()->getManager( server ), SimManager::isServer ); the object keeps no flag of its own.

//@WRITTEN 0x0041c9bc PlayerManager::PlayerManager
PlayerManager::PlayerManager()
{
   id = PlayerManagerId;
   missionEpoch = 0;
   endLatch = 0;
   missionStarted = 0;
   teamColumnCount    = 0;
   playerColumnCount  = 0;
   scoreboardVersion = 1;
   scoreboardColumnsBuilt = false;
   boardFrozen = 0;
   ssMissionStartFlag = 0;
   gameInfo[ 0 ] = 0;
   shellLatch = true;
}

// Drain the priority-message queue, then for each rep delete its vehicle through deleteObject, free its vehicle blob and
// score cells, and the rep itself; the member vectors and SimObject then destruct.  It touches no global.
//@WRITTEN 0x0041ca8c PlayerManager::~PlayerManager
PlayerManager::~PlayerManager()
{
   while( priorityMessages.size() )
      popFrontOwnedArray();
   for( int i = 0; i < playerReps.size(); i++ )
   {
      if( playerReps[ i ]->vehicle )
         playerReps[ i ]->vehicle->deleteObject();
      PlayerRep *rep = playerReps[ i ];
      delete rep;
   }
}

// The original callers pass a PlayerManager receiver, so this is a member.
//@WRITTEN 0x0041cb98 PlayerManager::postSequencedEvent
void PlayerManager::postSequencedEvent( float delay )
{
   Int32 message = ( ++gSsCanvasEpoch << 16 ) | SSMissionMsg_Canvas;
   SimMessageEvent::post( this, getManager()->getCurrentTime() + delay, message );
}

// The priority-message queue (PlayerManager::priorityMessages) and the dialog that shows it, then the client's scoreboard
// receive halves.

// A copy of the text (strlen + 1, then Borland's inline strcpy) is appended to the queue: ++count, grow when the
// count passes the array size, store at count - 1 -- Vector::push_back.
//@WRITTEN 0x0041cc30 PlayerManager::appendCopiedStringToVector
void PlayerManager::appendCopiedStringToVector( const char *text )
{
   char *copy = new char[ strlen( text ) + 1 ];
   strcpy( copy, text );
   priorityMessages.push_back( copy );
}

// The queue owns its strings: the front one is delete[]'d, then the rest close the gap
// (memmove of count - 1 pointers) and the count drops by one while it is above zero -- Vector::erase( 0 ).
//@WRITTEN 0x0041cc90 PlayerManager::popFrontOwnedArray
void PlayerManager::popFrontOwnedArray()
{
   if( priorityMessages.size() )
   {
      delete [] priorityMessages[ 0 ];
      priorityMessages.pop_front();
   }
}
void saveMapViewPrefs();

// The origin is stored by an inline taking the Point2F by value.
static inline void setWorldBounds( Point2F origin )
{
   gServerSettings.worldBoundsX = origin.x;
   gServerSettings.worldBoundsY = origin.y;
}

// Both managers store the origin in the world-bounds pair.  The
// Server manager then tells every player's client: one HudMapViewOffsetEvent {Guaranteed|Ordered, address { 0, 0x273, rep id }, x, y} per
// rep, the count re-read every pass.  Any other manager (a client) saves the view preferences and flushes the texture cache.
//@WRITTEN 0x0041ccd8 PlayerManager::saveMapViewAndFlush
void PlayerManager::saveMapViewAndFlush( Point2F offset )
{
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      setWorldBounds( offset );
      for( Int32 i = 0; i < playerReps.size(); i++ )
      {
         HudMapViewOffsetEvent *ev = new HudMapViewOffsetEvent( playerReps[ i ]->id, offset );
         manager->postCurrentEvent( ev );
      }
   }
   else
   {
      setWorldBounds( offset );
      saveMapViewPrefs();
      Console->evaluate( "flushTextureCache();", false, 0, 0 );
   }
}

// storeSecondaryManagerString (messageBox's console arm):
//     skipLocal: getManager( 2 ) non-null -> skipId = its id ; null -> skipLocal = 0
//     per rep: skipLocal && rep->id == skipId -> next ;
//              rep->id != target and the rep's flag word does not hold the mask -> next ;
//              ServerPriorityMessageEvent( 0x120 B, type 0x465, Guaranteed|Ordered, address { 0, 0x273,
//              rep->id }, strncpy( the event's text, text, 0xff ) ) posted through the manager
// getManager(2) is SimGame::CLIENT in this tree's enum.
//@WRITTEN 0x0041ce2c PlayerManager::storeSecondaryManagerString
void PlayerManager::storeSecondaryManagerString( const char *text, UInt8 teamMask, Int32 targetId,
                                                 bool skipLocal )
{
   Int32 skipId;                                                     // read only when skipLocal
   Int32 i;
   if( skipLocal )
   {
      SimManager *local = SimGame::get()->getManager( SimGame::CLIENT );
      if( local )
         skipId = local->getId();
      else
         skipLocal = false;
   }

   for( i = 0; i < playerReps.size(); i++ )
   {
      if( skipLocal && playerReps[ i ]->id == skipId )
         continue;
      if( playerReps[ i ]->id == targetId || ( playerReps[ i ]->team & teamMask ) )
      {
         ServerPriorityMessageEvent *ev = new ServerPriorityMessageEvent( playerReps[ i ]->id, text );
         manager->postCurrentEvent( ev );
      }
   }
}

// postChatTextEvent: a 0x120-byte event built on the stack and handed to the
// receiver's own processEvent, not posted.  Type 0x465, Guaranteed | Ordered,
// address { 0, 0x273, the receiver's manager's object id }, and strncpy( the event's text, text, 0xff ),
// not terminated at 0xff, as the CRT's is not.  Three words of the event and the text tail are never written;
// the frame is not zeroed here either.
//@WRITTEN 0x0041cf84 PlayerManager::postChatTextEvent
void PlayerManager::postChatTextEvent( const char *text )
{
   // The (id, text) inline constructor of ServerPriorityMessageEvent (type 0x465): the compiler
   // inlines the Persistent::Base, SimEvent and leaf vptr stores itself.  The id is read before
   // the base stores.
   ServerPriorityMessageEvent ev( getManager()->getId(), text );

   (void) processEvent( &ev );
}

// destroyObjectArrayOfArrays: frees every PlayerRep.  ESCSDelegate::onConnectionDropped's
// client arm calls it on the client's manager.  Clears the mission-started byte, deletes each
// rep's controlled vehicle and the rep itself, empties the vector, frees the scoreboard tables
// and sets the shell latch.
//@WRITTEN 0x0041d00c PlayerManager::destroyObjectArrayOfArrays
void PlayerManager::destroyObjectArrayOfArrays()
{
   missionStarted = 0;
                                                         // static (ssMissionClockArmed) is the SERVER's
   for( int i = 0; i < playerReps.size(); i++ )
   {
      if( playerReps[i]->vehicle )
         playerReps[i]->vehicle->deleteObject();
      delete playerReps[i];
   }
   playerReps.setSize( 0 );
   freeScoreboardTables();
   shellLatch = true;
}

// onAdd: on the server's manager posts two SimMessageEvents, times 475170.0f
// (message 5) and 475200.0f (message 6), and builds the scoreboard columns.  The two times are
// absolute: 5.5 days of manager time and 30 s before it, with epoch 0.
//@WRITTEN 0x0041d0a0 PlayerManager::onAdd
bool PlayerManager::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      // simEv.h's inline post( notify, time, msg ), twice: each inlining keeps its own copy of
      // `notify` on the stack and posts through vtbl[0x50] with currentEvent false.
      SimMessageEvent::post( this, 475170.0f, 5 );
      SimMessageEvent::post( this, 475200.0f, 6 );
      buildScoreboardColumns();
   }
   return true;
}

// onRemove.  The mission-start flag, which the locomotion and sensor updates read,
// is cleared only by the server's manager.
//@WRITTEN 0x0041d1b4 PlayerManager::onRemove
void PlayerManager::onRemove()
{
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      ssMissionStartFlag = 0;
   freeScoreboardTables();
   Parent::onRemove();
}

// freeScoreboardTables.  Order preserved exactly; it is not the order one would
// write fresh (the two header vectors are freed with their mirrors updated at different points).
//@WRITTEN 0x0041d1e4 PlayerManager::freeScoreboardTables
void PlayerManager::freeScoreboardTables()
{
   scoreboardVersion = 0;

   int i;

   if( teamColumnHeaders.size() )
   {
      for( i = 0; i < teamColumnHeaders.size(); i++ )
         delete [] teamColumnHeaders[i];
      teamColumnHeaders.clear();
   }
   teamColumnCount = 0;

   if( playerColumnHeaders.size() )
   {
      for( i = 0; i < playerColumnHeaders.size(); i++ )
         delete [] playerColumnHeaders[i];
      playerColumnHeaders.clear();
   }
   playerColumnCount = 0;

   for( i = 0; i < TeamScoreCellTables; i++ )
      teamScoreCells[i].clear();

   for( i = 0; i < playerReps.size(); i++ )          // the rep vector, as in the original
   {
      playerReps[i]->scoreCells.clear();
      playerReps[i]->scoreCellSeq = -1;
   }

   // The thaw: the last store of the body.  freeScoreboardTables is called from
   // destroyObjectArrayOfArrays, onRemove, buildScoreboardColumns and resizeScoreboardArrays (every
   // start==0 page of a 0x45f), so a client frozen by mission-lifecycle subtype 4 that then
   // rebuilds its board starts accepting rows again; only subtype 7 would otherwise clear the byte.
   boardFrozen = 0;
}

// broadcastPlayerInfoToAll: one PlayerInfoEvent (new 0xa8) per rep in the vector,
// addressed to that rep's id and carrying the given rep's own id, name, squad
// and team mask, posted through the manager.  The count is re-read every pass.  The
// setTeam console arm calls it after the rep takes the new mask.
//@WRITTEN 0x0041d2c0 PlayerManager::broadcastPlayerInfoToAll
void PlayerManager::broadcastPlayerInfoToAll( PlayerRep *rep )
{
   for( Int32 i = 0; i < playerReps.size(); i++ )
   {
      PlayerRep *to = playerReps[ i ];
      PlayerInfoEvent *out = new PlayerInfoEvent( to->id, rep->id, rep->name, rep->squad, rep->team );
      manager->postCurrentEvent( out );
   }
}

// buildScoreboardColumns: frees the tables, then reads $ScoreBoard::PlayerColumnHeader1,
// 2, .. (numbered from one) until the variable is empty or the header vector holds 49 (a
// literal cap: a scoreboard configured with more columns stops at 49), sets each rep's cells to
// that count, and, when gServerSettings.teamsEnabled, does the same for the team columns.  Last it
// sends the columns to every client.  The variables ScoreBoard::PlayerColumnFunction%d and
// ScoreBoard::TeamColumnFunction%d (no leading `$`) are not read here.
//
// One function-level `n` counts both header loops, each a `for( n = 1; ; )` that breaks at the cap: in a `for` body the
// strnew temporaries weigh four times as much as in a `do` body and outrank n, which stays in its slot.
//@WRITTEN 0x0041d32c PlayerManager::buildScoreboardColumns
void PlayerManager::buildScoreboardColumns()
{
   Int32 i;

   freeScoreboardTables();

   const char *s;
   char buf[256];
   int n;
   for( n = 1; ; )
   {
      sprintf( buf, "$ScoreBoard::PlayerColumnHeader%d", n++ );

      s = Console->getVariable( buf );
      if( !s || !*s )
         break;

      playerColumnHeaders.push_back( strnew( s ) );
      if( playerColumnHeaders.size() >= 0x31 )
         break;
   }

   playerColumnCount = playerColumnHeaders.size();

   if( playerColumnCount )
      for( i = 0; i < playerReps.size(); i++ )    // the rep vector, as in the original
         playerReps[i]->scoreCells.resizeTo( playerColumnCount );

   // The whole team pass (headers, count, cell resize) is skipped straight to the send loop when
   // gServerSettings.teamsEnabled is clear.
   if( gServerSettings.teamsEnabled )
   {
      for( n = 1; ; )
      {
         sprintf( buf, "$ScoreBoard::TeamColumnHeader%d", n++ );

         s = Console->getVariable( buf );
         if( !s || !*s )
            break;

         teamColumnHeaders.push_back( strnew( s ) );
         if( teamColumnHeaders.size() >= 0x31 )
            break;
      }

      teamColumnCount = teamColumnHeaders.size();

      if( teamColumnCount )
         for( i = 0; i < TeamScoreCellTables; i++ )
            teamScoreCells[i].resizeTo( teamColumnCount );
   }

   // Push the new column model to every connected client.
   for( i = 0; i < playerReps.size(); i++ )
      sendScoreboardColumns( playerReps[i]->id );
}

// Both loops post one event even when their column count is zero.  The original loop tests start + taken
// against the count before advancing start, so the event's taken is read twice and start moves only when the loop goes round again.
//@WRITTEN 0x0041d538 PlayerManager::sendScoreboardColumns
void PlayerManager::sendScoreboardColumns( int destId )
{
   Int32 start = 0;
   for( ;; )
   {
      ScoreColumnInfoEvent *ev = new ScoreColumnInfoEvent( destId, this, true, start );
      manager->postCurrentEvent( ev );
      if( ev->taken + start < playerColumnCount )
         start += ev->taken;
      else
         break;
   }
   start = 0;
   for( ;; )
   {
      ScoreColumnInfoEvent *ev = new ScoreColumnInfoEvent( destId, this, false, start );
      manager->postCurrentEvent( ev );
      if( ev->taken + start < teamColumnCount )
         start += ev->taken;
      else
         break;
   }
   PlayerRep *target = findEntryById( destId );
   if( target )
      target->scoreCellSeq = -1;
}

// The client's half of a scoreboard row: a player row replaces the named rep's score cells, a team row
// (only when teams are on) one of the four team rows.  An unknown player id is dropped.
//@WRITTEN 0x0041d5e8 PlayerManager::copyScoreboardNamesForEvent
void PlayerManager::copyScoreboardNamesForEvent( const ScoreRowInfoEvent *ev )
{
   if( ev->isPlayerRow )
   {
      PlayerRep *rep = findEntryById( ev->rowId );
      if( rep )
         ev->copyNamesIntoPointerArray( &rep->scoreCells );
   }
   else if( gServerSettings.teamsEnabled )
   {
      // review note (b): the sender's row ids are the table index 0..TeamScoreCellTables-1 (sendUpdatedScoreboardRows)
      if( ev->rowId >= 0 && ev->rowId < TeamScoreCellTables )
         ev->copyNamesIntoPointerArray( &teamScoreCells[ ev->rowId ] );
   }
#line 532
}

//@WRITTEN 0x0041d630 PlayerManager::sendUpdatedScoreboardRows
void PlayerManager::sendUpdatedScoreboardRows( Int32 id )
{
   PlayerRep *tgt = findEntryById( id );
   if( !tgt )
      return;
   updateScoreBoard();
   Int32 i;
   ScoreRowInfoEvent *ev;
   if( playerColumnCount )
      for( i = 0; i < playerReps.size(); i++ )
      {
         if( playerReps[i]->scoreCells.version > tgt->scoreCellSeq )
         {
            ev = new ScoreRowInfoEvent( id, true, playerReps[i]->id, &playerReps[i]->scoreCells );
            manager->postCurrentEvent( ev );
         }
      }
   if( teamColumnCount )
      for( i = 0; i < TeamScoreCellTables; i++ )
         if( teamScoreCells[i].version > tgt->scoreCellSeq )
         {
            ev = new ScoreRowInfoEvent( id, false, i, &teamScoreCells[i] );
            manager->postCurrentEvent( ev );
         }
   tgt->scoreCellSeq = scoreboardVersion;
}

//@WRITTEN 0x0041d750 PlayerManager::requestScoreInfo
void PlayerManager::requestScoreInfo( Int32 requestKind )
{
   // the scoreboard-intake freeze flag: a frozen board posts nothing.
   if( boardFrozen )
      return;
   ScoreInfoRequestEvent *ev = new ScoreInfoRequestEvent( manager->getId(), requestKind );
   manager->postCurrentEvent( ev );
}

//@WRITTEN 0x0041d80c postPreloadRequest
void postPreloadRequest(PlayerManager *pm)
{
   if(Console->getBoolVariable("$pref::preLoad", true))
   {
      PreLoadEvent *ev = new PreLoadEvent(pm->getManager()->getId(), "");
      ev->address.set(PlayerManagerId, ServerManagerId);
      pm->getManager()->postCurrentEvent(ev);
   }
}

// The match limits postMissionStatusMessage consumes directly.  The spawn counter it
// moves is the rep's own spawn counter (PlayerRep::spawnsUsed).  FearCSDelegate::onAdd
// owns the server-side initialization of all three match limits.  scheduleNextRoundTimer
// consumes the time global directly.

// updateScoreBoard on the live manager, built from the helpers in ssMissionLifecycle.cpp (which carry the
// four-arm dirty check, the version stamp and the wrap tail), then sendUpdatedScoreboardRows.  Two callers:
// processEvent's ScoreInfoRequest arm (the connect "pull" case) and endMission, once per client, after the
// rep's flag is cleared and before the mission-end post.
static float lastScoreBoardUpdate = 0.0f;
const Int32 SS_SCOREBOARD_TEAM_ARGS[ 4 ] = { 1, 2, 4, 8 };

//@WRITTEN 0x0041d8d4 PlayerManager::updateScoreBoard
void PlayerManager::updateScoreBoard()
{
   if( lastScoreBoardUpdate == manager->getCurrentTime() )   // at most once per clock value
      return;
   lastScoreBoardUpdate = manager->getCurrentTime();

   bool changed = false;
   Int32 i, j;
   char buffer[ 256 ];
   const char *function;
   const char *value;

   // The player rows: the column function, numbered from one, is called with the player's id.
   if( playerColumnCount )
      for( i = 0; i < playerReps.size(); i++ )
         for( j = 0; j < playerColumnCount; j++ )
         {
            sprintf( buffer, "ScoreBoard::PlayerColumnFunction%d", j + 1 );
            function = Console->getVariable( buffer );
            value = 0;
            if( function && *function )
            {
               sprintf( buffer, "%s(%d);", function, playerReps[ i ]->id );
               value = Console->evaluate( buffer, false );
            }
            if( playerReps[ i ]->scoreCells.strings[ j ] || value )
            {
               if( !value )
               {
                  delete [] playerReps[ i ]->scoreCells.strings[ j ];
                  playerReps[ i ]->scoreCells.strings[ j ] = 0;
                  playerReps[ i ]->scoreCells.version = scoreboardVersion + 1;
                  changed = true;
               }
               else if( !playerReps[ i ]->scoreCells.strings[ j ] ||
                        stricmp( playerReps[ i ]->scoreCells.strings[ j ], value ) )
               {
                  delete [] playerReps[ i ]->scoreCells.strings[ j ];
                  playerReps[ i ]->scoreCells.strings[ j ] = strnew( value );
                  playerReps[ i ]->scoreCells.version = scoreboardVersion + 1;
                  changed = true;
               }
            }
         }

   // The team rows: the team function is called with the team's mask.
   if( teamColumnCount )
      for( i = 0; i < TeamScoreCellTables; i++ )
         for( j = 0; j < teamColumnCount; j++ )
         {
            sprintf( buffer, "ScoreBoard::TeamColumnFunction%d", j + 1 );
            function = Console->getVariable( buffer );
            value = 0;
            if( function && *function )
            {
               sprintf( buffer, "%s(%d);", function, SS_SCOREBOARD_TEAM_ARGS[ i ] );
               value = Console->evaluate( buffer, false );
            }
            if( teamScoreCells[ i ].strings[ j ] || value )
            {
               if( !value )
               {
                  delete [] teamScoreCells[ i ].strings[ j ];
                  teamScoreCells[ i ].strings[ j ] = 0;
                  teamScoreCells[ i ].version = scoreboardVersion + 1;
                  changed = true;
               }
               else if( !teamScoreCells[ i ].strings[ j ] ||
                        stricmp( teamScoreCells[ i ].strings[ j ], value ) )
               {
                  delete [] teamScoreCells[ i ].strings[ j ];
                  teamScoreCells[ i ].strings[ j ] = strnew( value );
                  teamScoreCells[ i ].version = scoreboardVersion + 1;
                  changed = true;
               }
            }
         }

   // A new board version; when the counter wraps every row and every client starts again.
   if( changed )
   {
      Int32 previous = scoreboardVersion;
      scoreboardVersion++;
      if( scoreboardVersion < previous )
      {
         scoreboardVersion = 0;
         for( i = 0; i < playerReps.size(); i++ )
         {
            playerReps[ i ]->scoreCells.version = 0;
            playerReps[ i ]->scoreCellSeq = -1;
         }
         for( i = 0; i < TeamScoreCellTables; i++ )
            teamScoreCells[ i ].version = 0;
      }
   }
}

// The client's half of a scoreboard column batch: a batch that starts at column 0 first sizes the
// tables -- the player columns free every table, take the total and size each rep's score cells; the team columns take the total and
// size the four team rows -- then every batch appends its names (appendStringToScoreboardColumn).
//@WRITTEN 0x0041dd1c PlayerManager::resizeScoreboardArrays
void PlayerManager::resizeScoreboardArrays( const ScoreColumnInfoEvent *ev )
{
   Int32 i;
   if( ev->playerColumns )
   {
      if( ev->start == 0 )
      {
         freeScoreboardTables();
         playerColumnCount = ev->total;
         if( playerColumnCount )
            for( i = 0; i < playerReps.size(); i++ )
               playerReps[ i ]->scoreCells.resizeTo( playerColumnCount );
      }
   }
   else if( ev->start == 0 )
   {
      teamColumnCount = ev->total;
      for( i = 0; i < TeamScoreCellTables; i++ )
         teamScoreCells[ i ].resizeTo( teamColumnCount );
   }
   ev->appendStringToScoreboardColumn( this );
   scoreboardColumnsBuilt = true;
}

// The mission-start hook for one client.  An id with no rep does nothing at all, not even the
// latch.  The first call of a mission runs the script hook onMissionStart( id ) and raises the
// mission-start flag; every call raises missionStarted.  Then a GameStatusEvent
// goes to every client, and the client's own record decides the last step: if its flag is clear a
// SimMessageEvent (message 0) goes to the ActionCoordinator,
// if set a VehicleCreateRequestEvent (index -2, sender = id) is built on the stack and handed to
// processEvent directly (not queued).
//@WRITTEN 0x0041ddb8 invokeOnMissionStart
void invokeOnMissionStart( PlayerManager *pm, Int32 id )
{
   PlayerRep *rep = pm->findEntryById( id );
   if( !rep )
      return;
   if( !pm->missionStarted )
   {
      char buffer[ 10 ];
      itoa( id, buffer, 10 );
      Console->executef( 2, "onMissionStart", buffer );
      ssMissionStartFlag = 1;
   }
   pm->missionStarted = 1;

   for( Int32 i = 0; i < pm->playerReps.size(); i++ )
   {
      PlayerRep *client = pm->playerReps[ i ];
      GameStatusEvent *ev = new GameStatusEvent;
      ev->address.set( PlayerManagerId, client->id );
      pm->getManager()->postCurrentEvent( ev );
   }

   if( rep->autoDrop )
   {
      pm->processEvent( &VehicleCreateRequestEvent( id ) );
   }
   else
   {
      SimMessageEvent *ev = new SimMessageEvent;
      ev->flags.set( SimEvent::Guaranteed );
      ev->flags.set( SimEvent::Ordered );
      ev->address.set( ActionCoordinatorId, id );
      ev->message = 0;
      pm->getManager()->postCurrentEvent( ev );
   }
}

// chooseTeamForNewPlayer: returns a team mask; `requested` is the connect payload's
// byte.  A player's team is a single-bit mask over four teams.
// With a saved game loaded it returns `requested`; with teams off it returns 4.
// Otherwise it counts the reps per team.  A rep whose mask is not one bit increments the dword below the array.
// Teams outside the allowed mask count as full.
// The smallest count wins, ties to the lowest index (strict '>' on the running minimum); the result is 1 << index.
//@WRITTEN 0x0041dfb0 PlayerManager::chooseTeamForNewPlayer
UInt8 PlayerManager::chooseTeamForNewPlayer( UInt8 requested )
{
   if( gCampaignRoster.saveGameLoaded )
      return requested;
   if( !gServerSettings.teamsEnabled )
      return 4;

   struct TeamCounts { Int32 c[ 4 ]; };
   static TeamCounts seeds = { { 0, 0, 0, 0 } };
   TeamCounts tc = seeds;

   int i;
   for( i = 0; i < playerReps.size(); i++ )
      tc.c[ bitMaskToIndex( playerReps[ i ]->team ) ]++;

   UInt8 allowed = !gServerSettings.teamsEnabled ? (UInt8) 0x0f : gServerSettings.allowedTeamMask;
   for( i = 0; i < 4; i++ )
      if( !( ( 1 << i ) & allowed ) )
         tc.c[ i ] = 0x7530;

   int best = 0;
   int low  = tc.c[ 0 ];
   for( i = 1; i < 4; i++ )
      if( low > tc.c[ i ] )
      {
         low  = tc.c[ i ];
         best = i;
      }
   return (UInt8) ( 1 << best );
}

extern void expandEscape(char *dest, const char *src);
void stripDisallowedLoadout( SimManager *manager, Vehicle *vehicle, bool quiet );

//@WRITTEN 0x0041e078 onPlayerAdd
void onPlayerAdd(PlayerManager *pm, UInt32 clientId, const char *name, const char *squad, char team, size_t blobLen,
                 void *blob, bool autoDrop)
{
   char nameEsc[1100];   // stable build: was 80; 22 letters above 127 take 88 (\xNN each)
   char squadEsc[1100];

   expandEscape(nameEsc, name);
   expandEscape(squadEsc, squad);
   Console->printf("%s %d %d \"%s\" \"%s\"", SimTagDictionary::getString(IDSTR_CONSOLE_JOIN), clientId, (BYTE)team, nameEsc, squadEsc);

   PlayerRep *rep = new PlayerRep;
   rep->id = clientId;
   rep->team = pm->chooseTeamForNewPlayer(team);
   rep->vehicleBlobSize = 0;
   rep->vehicleBlob = 0;
   rep->selectedVehicleDefinitionId = 0;
   rep->kills = 0;
   rep->deaths = 0;
   rep->spawnsUsed = 0;
   rep->ping = 0;
   rep->vehicle = 0;
   rep->autoDrop = autoDrop;
   rep->scoreCells.resizeTo(pm->playerColumnCount);

   Net::CSDelegate *del = dynamic_cast<ESCSDelegate *>(pm->getManager()->findObject(0x23));
   strcpy(rep->connection, SimTagDictionary::getString(pm->getManager(), IDSTR_UNKNOWN));
   const char *connectionString;
   if(del)
   {
      connectionString = del->getConnectionString(clientId);
      if(connectionString)
      {
         memcpy(rep->connection, connectionString, strlen(connectionString) + 1 > 0x20 ? 0x20 : strlen(connectionString) + 1);
         rep->connection[ sizeof( rep->connection ) - 1 ] = 0;
      }
   }

   SimGroup *stream = static_cast<SimGroup *>(pm->getManager()->findObject(rep->id));
   rep->psc = static_cast<PlayerPacketStreamClient *>(stream->findObject("PlayerPSC"));

   pm->makeDefaultPlayerName(name, rep->name);
   if(squad && squad[0])
   {
      strncpy( rep->squad, squad, sizeof( rep->squad ) - 1 );
      rep->squad[ sizeof( rep->squad ) - 1 ] = 0;
   }
   else
      strcpy(rep->squad, SimTagDictionary::getString(IDSTR_UNKNOWN));

   for(int i = 0; i < pm->playerReps.size(); i++)
   {
      postPlayerAddEvent(pm->getManager(), rep, pm->playerReps[i]->id);
      postPlayerAddEvent(pm->getManager(), pm->playerReps[i], rep->id);
      postPlayerSelectVehicleEvent(pm->getManager(), rep->id, pm->playerReps[i]->id, pm->playerReps[i]->vehicleBlob,
                                   pm->playerReps[i]->vehicleBlobSize);
   }
   pm->playerReps.push_back(rep);
   postPlayerAddEvent(pm->getManager(), rep, rep->id);
   handlePlayerVehicleSelect(pm, blob, blobLen, rep->id);

   if(pm->cdTrackCycle.size())
   {
      CDAudioCommandEvent *ev = new CDAudioCommandEvent;
      ev->count = pm->cdTrackCycle.size();
      for(int i = 0; i < pm->cdTrackCycle.size(); i++)
         ev->tracks[i] = pm->cdTrackCycle[i];
      ev->command = CDAudioSetPlaylist;
      ev->flags.set(SimEvent::Guaranteed);
      ev->flags.set(SimEvent::Ordered);
      ev->address.set(0x273, rep->id);
      pm->getManager()->postCurrentEvent(ev);
   }

   if(pm->endLatch)
   {
      SimMessageEvent *ev = new SimMessageEvent;
      ev->flags.set(SimEvent::Guaranteed);
      ev->flags.set(SimEvent::Ordered);
      ev->message = 4;
      ev->address.set(0x273, rep->id);
      pm->getManager()->postCurrentEvent(ev);
   }

   const char *motd = NULL;
   if(!gCampaignRoster.saveGameLoaded)
   {
      Console->executef(2, "exec", "motd.cs");
      motd = Console->getVariable("motd");
      if(motd && strlen(motd) > 0)
      {
         char buf[64];
         sprintf(buf, "%d", rep->id);
         Console->executef(4, "say", buf, "0", motd);
      }
   }

   if(Console->isFunction("player::onAdd"))
   {
      char buf[64];
      sprintf(buf, "%d", rep->id);
      Console->executef(2, "player::onAdd", buf);
   }

   if(!gCampaignRoster.saveGameLoaded)
   {
      bool useMotd = false;
      if(motd && strlen(motd) > 0 && strlen(motd) + strlen(pm->gameInfo) + 0x1e < 0x400)
         useMotd = true;
      if(useMotd)
      {
         char buf[1024];
         sprintf(buf, "<Jc><F2>%s<Jl>\n\n%s", motd, pm->gameInfo);
         GameInfoEvent *ev = new GameInfoEvent(rep->id, buf);
         pm->getManager()->postCurrentEvent(ev);
      }
      else
      {
         GameInfoEvent *ev = new GameInfoEvent(rep->id, pm->gameInfo);
         pm->getManager()->postCurrentEvent(ev);
      }
   }
}


// makeDefaultPlayerName: the requested name, cut to 63 characters, or when another player
// already has it (case-insensitively) the first free one of "<name>2" .. "<name>99", the base cut to 59
// characters.  The hundredth "bob" keeps the last candidate.  No name at all gives the tag's default.
//@WRITTEN 0x0041e83c PlayerManager::makeDefaultPlayerName
void PlayerManager::makeDefaultPlayerName( const char *name, char *out )
{
   if( name && *name )
   {
      char candidate[ 64 ];
      char base[ 64 ];
      strncpy( candidate, name, sizeof( candidate ) - 1 );
      candidate[ sizeof( candidate ) - 1 ] = 0;
      Int32 suffix = 2;
      while( findEntryByName( candidate ) && suffix < 100 )
      {
         strncpy( base, name, 59 );
         base[ 59 ] = 0;
         sprintf( candidate, "%s%d", base, suffix );
         suffix++;
      }
      strcpy( out, candidate );
   }
   else
      strcpy( out, SimTagDictionary::getString( IDSTR_UNKNOWN ) );
}

// onPlayerRemove: called by the connection delegate for a dropped, errored or kicked
// client.  Walks the rep vector; for the rep whose id matches it prints the removal message,
// runs the script hook player::onRemove if it exists, notifies and deletes the rep's vehicle,
// frees the rep's score cells and the rep itself and erases it from the vector (no advance:
// the next rep slid into this slot, and the end is re-read every pass).
// Every other rep gets a PlayerRemoveEvent( id ) addressed to it.
//@WRITTEN 0x0041e90c PlayerManager::onPlayerRemove
void PlayerManager::onPlayerRemove( Int32 id )
{
   PlayerRep **it = playerReps.begin();
   while( it != playerReps.end() )
   {
      if( id == (*it)->id )
      {
         Console->printf( "%s %d", SimTagDictionary::getString( IDSTR_CONSOLE_DROP ), id );
         if( Console->isFunction( "player::onRemove" ) )
         {
            char text[ 64 ];                                             // the original frame is 0x44, so the buffer is 64 bytes
            sprintf( text, "%d", (*it)->id );
            Console->executef( 2, "player::onRemove", text );
         }

         if( (*it)->vehicle )
         {
            ( (*it)->vehicle )->notifyPlayerRemoved();
            (*it)->vehicle->deleteObject();
         }

         PlayerRep *rep = *it;
         delete rep;
         playerReps.erase( it );
      }
      else
      {
         PlayerRemoveEvent::post( manager, id, (*it)->id );
         it++;
      }
   }
}


// findEntryById: id 0 returns NULL before any read of the manager; the array is
// loaded once, the count re-read every pass.
//@WRITTEN 0x0041ea50 PlayerManager::findEntryById
PlayerRep *PlayerManager::findEntryById( Int32 id )
{
   if( !id )
      return 0;
   int i = 0;
   for( PlayerRep **p = playerReps.address(); i < playerReps.size(); i++, p++ )
      if( id == (*p)->id )
         return *p;
   return 0;
}

// findEntryByVehicle: findEntryById's twin against the rep's vehicle; vehicle 0 returns NULL
// before the manager is read.  Callers: postMissionStatusMessage, placeNavMarker and the server
// console's per-vehicle queries.  It matches a vehicle pointer, never a type id.
//@WRITTEN 0x0041ea84 PlayerManager::findEntryByVehicle
PlayerRep *PlayerManager::findEntryByVehicle( SimObject *vehicle )
{
   if( !vehicle )
      return 0;
   int i = 0;
   for( PlayerRep **p = playerReps.address(); i < playerReps.size(); i++, p++ )
      if( vehicle == (*p)->vehicle )
         return *p;
   return 0;
}

//@WRITTEN 0x0041eabc PlayerManager::findEntryByName
PlayerRep *PlayerManager::findEntryByName( const char *name )
{
   if( !name )
      return 0;
   for( int i = 0; i < playerReps.size(); i++ )
      if( !stricmp( playerReps[ i ]->name, name ) )
         return playerReps[ i ];
   return 0;
}

//@WRITTEN 0x0041eb08 postEventToPeerManager
void postEventToPeerManager(PlayerManager *pm, bool ready)
{
   if(SimGame::get()->getManager(SimGame::SERVER) != pm->getManager())
   {
      PlayerReadyEvent *ev = new PlayerReadyEvent(ServerManagerId, pm->getManager()->getId(), ready);
      pm->getManager()->postCurrentEvent(ev);
   }
}

// startMission.  Reached by processEvent's subtype-0 arm and by the server console's
// resetPlayerManager.
// It clears Gui::AllStaticsGhosted and the mission-started latch.  On the server's manager it clears the
// mission-start flag; on a client it plays the mission-start sound.  Then, per rep, it clears the rep's
// flag and, on the server, posts a SimMessageEvent{ Guaranteed|Ordered, message 0 } addressed to that rep.
//@WRITTEN 0x0041eb5c PlayerManager::startMission
void PlayerManager::startMission()
{
   Console->setBoolVariable( "Gui::AllStaticsGhosted", false );
   missionStarted = 0;
   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
      ssMissionStartFlag = 0;
   else
      Sfx::Manager::Play( manager, IDCV_MISSION_COMPLETE );

   for( int i = 0; i < playerReps.size(); i++ )
   {
      PlayerRep *rep = playerReps[ i ];
      rep->ready = 0;
      if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      {
         SimMessageEvent *ev = new SimMessageEvent;
         ev->flags.set( SimEvent::Guaranteed );
         ev->flags.set( SimEvent::Ordered );
         ev->message = 0;
         ev->address.set( PlayerManagerId, rep->id );
         manager->postCurrentEvent( ev );
      }
   }
}

// clearAllPlayerScoreFields: what serverResetScores calls.  Clears every rep's kills
// and deaths and leaves the third numeric column alone: "reset scores" clears the
// kill/death tally.
//@WRITTEN 0x0041ec7c PlayerManager::clearAllPlayerScoreFields
void PlayerManager::clearAllPlayerScoreFields()
{
   for( int i = 0; i < playerReps.size(); i++ )
   {
      playerReps[i]->kills  = 0;
      playerReps[i]->deaths = 0;
   }
}

// Arms the mission clock.  Bumps the epoch (before the early-out, so a zero-minute mission still invalidates every timer in
// flight), then posts up to three SimMessageEvents through the manager's own postEvent (slot 0x50, not current): the end of the mission at
// now + minutes * 60 (message tag 3), the 60-second warning (tag 1; a one-minute mission gets it at now + 3 instead of end - 60) and the
// 30-second warning (tag 2), the last two only when their time is positive.  Each message is ( epoch << 16 ) | tag, the epoch re-read.
//@WRITTEN 0x0041ecb0 PlayerManager::scheduleNextRoundTimer
void PlayerManager::scheduleNextRoundTimer()
{
   missionEpoch++;
   Int32 minutes = gServerSettings.missionMinutes;
   float end = (float) ( minutes * 60 ) + manager->getCurrentTime();
   if( minutes > 0 )
   {
      SimMessageEvent::post( this, end, ( missionEpoch << 16 ) | 3 );
      float warn = ( minutes > 1 ) ? end - 60.0f
                                   : manager->getCurrentTime() + 3.0f;
      if( warn > 0.0f )
         SimMessageEvent::post( this, warn, ( missionEpoch << 16 ) | 1 );
      float thirtySecondWarn = end - 30.0f;
      if( thirtySecondWarn > 0.0f )
         SimMessageEvent::post( this, thirtySecondWarn, ( missionEpoch << 16 ) | 2 );
   }
}


// The current mission name, copied with its terminator forced (0x3f characters).
static inline void setMissionName( const char *name )
{
   strncpy( gServerSettings.serverName, name ? name : "", sizeof( gServerSettings.serverName ) - 1 );
   gServerSettings.serverName[ sizeof( gServerSettings.serverName ) - 1 ] = 0;
}

// endMission.  The mission epoch is bumped on every call; a set end latch returns at once (one-shot).
// Otherwise it sets the latch, runs the script hook onMissionEnd, and per rep (vector order) clears the rep's
// flag, sends the updated scoreboard rows, posts a SimMessageEvent{ Guaranteed|Ordered, message 4 }
// addressed to it, and flags the rep's vehicle for the shell-return sweep.  It ends with
// advanceMissionCyclingStage(), which clears the latch.
//@WRITTEN 0x0041eec4 PlayerManager::endMission
void PlayerManager::endMission()
{
   missionEpoch++;
   if( endLatch )
      return;
   endLatch = 1;
   Console->executef( 1, "onMissionEnd" );

   for( Int32 k = 0; k < playerReps.size(); k++ )
   {
      PlayerRep *rep = playerReps[ k ];
      rep->spawnsUsed = 0;
      sendUpdatedScoreboardRows( rep->id );

      SimMessageEvent *ev = new SimMessageEvent;
      ev->flags.set( SimEvent::Guaranteed );
      ev->flags.set( SimEvent::Ordered );
      ev->message = 4;
      ev->address.set( PlayerManagerId, rep->id );
      manager->postCurrentEvent( ev );
      if( rep->vehicle )
         rep->vehicle->previewMode = 1;
   }

   advanceMissionCyclingStage();
}

// returnToShellScreen, the client's half of the mission end (subtype 4): run the script's
// shell switch, push the wait room over the canvas unless it is already up and show its scoreboard tab,
// freeze the scoreboard intake, mark every vehicle as a preview and flush the dust manager's pool.
//@WRITTEN 0x0041efcc PlayerManager::returnToShellScreen
void PlayerManager::returnToShellScreen()
{
   shellLatch = true;
   Console->evaluate( "GoToShellRes();", true );
   Console->setBoolVariable( "Gui::AllStaticsGhosted", false );
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( !waitRoom )
   {
      canvas->onMessage( 0, IDGUI_WAIT_ROOM );
      waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   }
   waitRoom->focusControlByTag( IDSTR_TAB_SCOREBOARD );
   boardFrozen = 1;

   for( SimSetIterator obj( manager ); *obj; ++obj )
   {
      Vehicle *vehicle = dynamic_cast<Vehicle *>( *obj );
      if( vehicle )
         vehicle->previewMode = 1;
   }

   DustManager *dust = resolveEffectSubsystem( manager );
   if( dust )
      dust->releaseAllPooledEffects();
}

// advanceMissionCyclingStage.  The end latch is cleared first.  Then the next mission of the
// campaign cycle is chosen from the console variables $MissionCycling::Stage<n>:
//     walk n = 0, 1, ... until a stage equals the current mission name or a stage is empty;
//     a match selects the NEXT stage, and an empty next stage falls back to MissionCycling::Stage0;
//     with no match and no Stage0 the current name stays.
// The chosen name is copied back over the server name (63 characters, terminator forced), every client gets
// a MissionInfoEvent
// carrying it, a SimMessageEvent (message 9, the vehicle teardown, 0.5 s on) is queued on the manager's own queue,
// and the script hook loadMission( name ) runs.
//@WRITTEN 0x0041f13c PlayerManager::advanceMissionCyclingStage
void PlayerManager::advanceMissionCyclingStage()
{
   char buffer[ 128 ];
   endLatch = 0;
   bool found = false;
   Int32 n = 0;
   const char *name;
   const char *current = gServerSettings.serverName;
   do
   {
      sprintf( buffer, "$MissionCycling::Stage%d", n );
      name = Console->getVariable( buffer );
      if( !stricmp( name, current ) )
      {
         found = true;
         break;
      }
      n++;
   } while( *name );

   if( found )
   {
      n++;
      sprintf( buffer, "$MissionCycling::Stage%d", n );
      name = Console->getVariable( buffer );
      if( !*name )
         found = false;
   }
   if( !found )
   {
      name = Console->getVariable( "MissionCycling::Stage0" );
      if( *name )
         found = true;
   }
   if( !found )
      name = current;

   setMissionName( name );

   for( n = 0; n < playerReps.size(); n++ )
   {
      PlayerRep *rep = playerReps[ n ];
      MissionInfoEvent *info = new MissionInfoEvent( rep->id, gServerSettings.serverName );
      manager->postCurrentEvent( info );
   }

   PlayerManager *self = this;
   const float time = manager->getCurrentTime() + 0.5f;
   SimMessageEvent *teardown = new SimMessageEvent;
   teardown->time = time;
   teardown->message = SSMissionMsg_Teardown;
   self->postEvent( teardown, false );
   Console->executef( 2, "loadMission", gServerSettings.serverName );
}

extern void handlePlayerVehicleSelect( PlayerManager *pm, void *blob, size_t blobLen, long clientId );
extern void stopCurrentSfx();

// PlayerManager::processEvent.
//
// One `switch (event->type)` on the original event ids, 22 arms in all: 0x456 0x457 0x458 0x45b
// 0x45d, 0x45f 0x460 0x461 0x462 0x463 0x465 0x46e 0x46f 0x471 0x472, and 0x45e, 0x44e, 0x447,
// 0x401, 0x445, 0x44c, 0x44d.  Everything else is `return 0`.  Arms are written in source order.
// `default` returns false.
//
// Shape notes: a `volatile` local (PlayerAddEvent's ev) made every call load its second argument before the first; the plain pointer
// does not.  PreLoadEvent( Int32 senderManagerId, const char *name ): inline-ctor parameter slots follow the declaration order.  ONE event
// pointer reused by both PreLoad replies keeps it in a scratch register, and the squad-mate loop shares one counter.
//@WRITTEN 0x0041f2fc PlayerManager::processEvent
bool PlayerManager::processEvent(const SimEvent *event)
{
   switch( event->type )
   {
      // The camera arms jump to the original broadcast and answer its true; no server test precedes them.
      case SimCameraOrbitEventType:
         return broadcastCameraOrbitEvent( (const SimCameraOrbitEvent *) event );
      case SimCameraEasyEventType:
         return broadcastCameraEasyEvent( (const SimCameraEasyEvent *) event );

      // SimMessageEvent.  The payload is (epoch << 16) | subtype and the epoch varies, so the
      // switch is on the low half.  Every arm answers true; 10, 11 and 15..0x467 are holes.
      case SimMessageEventType:
      {
         const Int32 message = ( (const SimMessageEvent *) event )->message;

         switch( message & 0xffff )
         {
            case SSMissionMsg_PlayDemo:
               // The pre-debrief cinematic: the current mission brief's preDebriefRec resolved through the
               // resource manager, then played by script.
               {
                  char path[ 256 ];
                  SimGui::HudManager::setViewportFlags( true, false );
                  SimResource::get( manager )->getFullPath( gSsCurrentMissionBrief->preDebriefRec, path );
                  stopCurrentSfx();
                  Console->setVariable( "$temp", path );
                  Console->setBoolVariable( "$Gui::playingPreDebriefCin", true );
                  Console->evaluate( "playDemo($temp);", true );
               }
               return true;

            case SSMissionMsg_Canvas:
               if( ( (Int32) ( (UInt32) message & 0xffff0000UL ) ) >> 16 == gSsCanvasEpoch )
                  getSimCanvas( false );
               return true;

            case SSMissionMsg_Debrief:
               Console->evaluate( "forceToDebrief(*IDSTR_PLAYER_KILLED);", true );
               return true;

            case SSMissionMsg_SmallStatus:
               if( g_ssTeamHostilityDirty )
               {
                  for( Int32 i = 0; i < playerReps.size(); i++ )
                     postSmallStatusEvent( manager, playerReps[ i ]->id );
                  g_ssTeamHostilityDirty = 0;
               }
               break;

            case SSMissionMsg_Unfreeze:
               if( boardFrozen )
               {
                  boardFrozen = 0;
                  requestScoreInfo( 0 );
               }
               break;

            // The 30-second shutdown.  Posted at 475170 s (onAdd), so no match reaches it; written whole.
            case SSMissionMsg_ServerShutdown:
            {
               Console->printf( "automatic shutdown in 30 seconds" );
               for( Int32 i = 0; i < playerReps.size(); i++ )
               {
                  char kick[ 512 ];
                  sprintf( kick, "kick(%d, \"%s\");", playerReps[ i ]->id, SimTagDictionary::getString( IDSTR_SERVER_RESET ) );
                  Console->printf( "kicking %d", playerReps[ i ]->id );
                  Console->evaluate( "focusServer();", false );
                  Console->evaluate( kick, true );
               }
               break;
            }

            case SSMissionMsg_Quit:
               Console->evaluate( "quit();", true );
               break;

            case SSMissionMsg_Start:
               startMission();
               break;

            // The match-end timer: the epoch test, then endMission.
            case SSMissionMsg_End:
               if( ( (Int32) ( (UInt32) message & 0xffff0000UL ) ) >> 16 == missionEpoch )
               {
                  endMission();
               }
               break;

            // The two chat warnings: the epoch test, sprintf( tag 0x5314f, 60 or 30 ), then
            // ssPostReferencedChatMessage to recipient 0xf with the voice tag.
            case SSMissionMsg_Warn60:
               if( ( (Int32) ( (UInt32) message & 0xffff0000UL ) ) >> 16 == missionEpoch )
               {
                  char warning[ 256 ];
                  const char *format = SimTagDictionary::getString( manager, IDSTR_PM_END_WARN );   // spilled to a stack slot and reloaded for the push
                  sprintf( warning, format, 0x3c );
                  ssPostReferencedChatMessage( manager, 0xf, 0, warning, IDCV_60SEC_WARN );
               }
               break;
            case SSMissionMsg_Warn30:
               if( ( (Int32) ( (UInt32) message & 0xffff0000UL ) ) >> 16 == missionEpoch )
               {
                  char warning[ 256 ];
                  const char *format = SimTagDictionary::getString( manager, IDSTR_PM_END_WARN );   // spilled to a stack slot and reloaded for the push
                  sprintf( warning, format, 0x1e );
                  ssPostReferencedChatMessage( manager, 0xf, 0, warning, IDCV_30SEC_WARN );
               }
               break;

            case SSMissionMsg_ToShell:
               returnToShellScreen();
               break;

            case SSMissionMsg_Priority:
               showPriorityMessage();
               break;

            case SSMissionMsg_Teardown:
               for( Int32 i = 0; i < playerReps.size(); i++ )
                  if( playerReps[ i ]->vehicle )
                  {
                     manager->unregisterObject( playerReps[ i ]->vehicle );
                     Vehicle **slot = &playerReps[ i ]->vehicle;
                     delete *slot;
                     playerReps[ i ]->vehicle = 0;
                  }
               break;
         }
         break;
      }

      // HudMapViewOffsetEvent.
      case HudMapViewOffsetEventType:
         {
            const HudMapViewOffsetEvent *ev = (const HudMapViewOffsetEvent *) event;
            saveMapViewAndFlush( ev->offset );
         }
         break;

      // The client's PlayerAdd: a PlayerRep from the event, chat line, wait-room refresh.
      case PlayerAddEventType:
      {
         const PlayerAddEvent *ev = (const PlayerAddEvent *) event;
         PlayerRep *entry = new PlayerRep;
         entry->scoreCells.resizeTo( playerColumnCount );
         entry->id = ev->clientId;
         strcpy( entry->name, ev->name );
         strcpy( entry->squad, ev->squad );
         if( Console->getBoolVariable( "$pref::ChatCensor", false ) )
         {
            chatCensorText( entry->name );
            chatCensorText( entry->squad );
         }
         entry->team   = ev->teamMask;
         entry->kills  = ev->kills;
         entry->deaths = ev->deaths;
         entry->ping   = 0;
         entry->vehicle = 0;
         entry->vehicleBlobSize = 0;
         entry->vehicleBlob = 0;
         playerReps.push_back( entry );
         if( ev->clientId != manager->getId() )
         {
#if STARSIEGE_VERSION >= 1004
            // 1.004: a player who joins starts out not ignored
            ChatScheduler *chat = ChatScheduler::find( manager );
            if( chat )
               chat->ignorePlayer( ev->clientId, false );
#endif
            char line[ 256 ];
            const char *format = SimTagDictionary::getString( manager, IDSTR_PM_JOINED );
            sprintf( line, format, entry->name );
            ssPostChatMessage( manager, manager->getId(), 0, line, 0, 0.0f );
         }
         refreshWaitRoomForAddedPlayer( entry->id );
         break;
      }

      // The client's PlayerRemove.
      case PlayerRemoveEventType:
      {
         // The rep with the event's id gets chat line tag 0x5314e, its two arrays are freed (delete[] and freeArrayOfArrays),
         // the rep is deleted and erased from playerReps; then, whether a rep was found or not,
         // removeWaitRoomEntryForClient( id ), made after the erase.
         const Int32 removedId = ( (const PlayerRemoveEvent *) event )->pid;
         for( PlayerRep **it = playerReps.begin(); it != playerReps.end(); it++ )
            if( (*it)->id == removedId )
            {
               char line[ 256 ];
               const char *format = SimTagDictionary::getString( manager, IDSTR_PM_LEFT );
               sprintf( line, format, (*it)->name );
               ssPostChatMessage( manager, manager->getId(), 0, line, 0, 0.0f );
               PlayerRep *rep = *it;
               delete rep;
               playerReps.erase( it );
               break;
            }
         removeWaitRoomEntryForClient( removedId );
         break;
      }

      // PlayerSelectVehicleEvent from the wire: handlePlayerVehicleSelect( pm, payload, len, context )
      // keeps the loadout in two rep members.
      case PlayerSelectVehicleEventType:
      {
         const PlayerSelectVehicleEvent *sv = (const PlayerSelectVehicleEvent *) event;
         handlePlayerVehicleSelect( this, sv->payload, sv->payloadLen, sv->context );
         break;
      }

      // PlayerInfoEvent: the name / squad / team a client reports about player `playerId`.
      case PlayerInfoEventType:
      {
         const PlayerInfoEvent *ev = (const PlayerInfoEvent *) event;
         PlayerRep *entry = findEntryById( ev->playerId );
         if( !entry )
            break;

         if( !manager->isServer() )
            strcpy( entry->name, ev->name );
         else
            entry->name[ 0 ] = 0;
         strcpy( entry->squad, ev->squad );

         if( manager->isServer() && gServerSettings.teamsEnabled )
         {
            if( ( !gServerSettings.teamsEnabled ? (UInt8) 0x0f : gServerSettings.allowedTeamMask ) & ev->team )
               entry->team = ev->team;
            else
               for( Int32 b = 0; b < 4; b++ )
                  if( ( 1 << b ) & ( !gServerSettings.teamsEnabled ? (UInt8) 0x0f : gServerSettings.allowedTeamMask ) )
                  {
                     entry->team = (UInt8) ( 1 << b );
                     break;
                  }
         }
         else
            entry->team = ev->team;

         populateWaitRoomForClient( entry->id );

         if( manager->isServer() )
         {
            if( stricmp( ev->name, entry->name ) != 0 || !ev->name || !ev->name[ 0 ] )
               makeDefaultPlayerName( ev->name, entry->name );

            if( entry->vehicle )
               ( (Herc *) entry->vehicle )->buildDisplayName();

            for( Int32 i = 0; i < playerReps.size(); i++ )
            {
               PlayerRep *to = playerReps[ i ];
               PlayerInfoEvent *out = new PlayerInfoEvent( to->id, entry->id, entry->name, entry->squad, entry->team );
               manager->postCurrentEvent( out );
            }
         }
         break;
      }

      // MissionEndNotifyEvent: the text (a string tag when it names one) goes to $Dlg::Exit.
      case MissionEndNotifyEventType:
      {
         const MissionEndNotifyEvent *ev = (const MissionEndNotifyEvent *) event;
         const Int32 tag = SimTagDictionary::getDefine( manager, ev->message );
         const char *text;
         if( tag )
            text = SimTagDictionary::getString( manager, tag );
         else
            text = ev->message;
         if( text )
         {
            // The canvas ("simCanvas" lookup, downcast unchecked) and its delegate; the canvas itself is not
            // tested (a world with no simCanvas faults here).  The cast is evaluated before the console variable is set.
            SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
            SimGui::PlayDelegate *delegate = dynamic_cast<SimGui::PlayDelegate *>( canvas->getDelegate() );
            Console->setVariable( "Dlg::Exit", text );
            if( delegate )
               delegate->updateCursorAndMissionDialogs();
         }
         break;
      }

      // MissionInfoEvent: the mission name becomes the server name.
      case MissionInfoEventType:
      {
         const MissionInfoEvent *ev = (const MissionInfoEvent *) event;
         setMissionName( ev->missionName );
         clearWaitRoomIfClient();
         break;
      }

      // GameStatusEvent: the mission-started latch.
      case GameStatusEventType:
      {
         const GameStatusEvent *ev = (const GameStatusEvent *) event;
         missionStarted = 1;
         break;
      }

      // GameInfoEvent.
      case GameInfoEventType:
      {
         const GameInfoEvent *ev = (const GameInfoEvent *) event;
         storeManagerString( ev->info );
         break;
      }

      // PlayerSuicideEvent: remove and destroy the sender's vehicle.
      case PlayerSuicideEventType:
      {
         const PlayerSuicideEvent *ev = (const PlayerSuicideEvent *) event;
         for( Int32 i = 0; i < playerReps.size(); i++ )
            if( playerReps[ i ]->id == ev->senderManagerId && playerReps[ i ]->vehicle )
            {
               playerReps[ i ]->vehicle->notifyPlayerRemoved();
               clearNotify( playerReps[ i ]->vehicle );
               manager->unregisterObject( playerReps[ i ]->vehicle );
               Vehicle **slot = &playerReps[ i ]->vehicle;
               delete *slot;
               playerReps[ i ]->vehicle = 0;
            }
         break;
      }

      // PlayerReadyEvent.
      case PlayerReadyEventType:
      {
         const PlayerReadyEvent *ev = (const PlayerReadyEvent *) event;
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            handleTargetedVehicleEvent( ev );
         }
         else
         {
            PlayerRep *entry = findEntryById( ev->playerId );
            if( entry )
            {
               entry->ready = ev->ready;
               forceReturnToShell( entry->id, ev->refusalCode );
            }
         }
         break;
      }

      // PlayerResumeEvent.
      case PlayerResumeEventType:
         ( (ActionCoordinator *) manager->findObject( ActionCoordinatorId ) )->returnToPlayScreen();
         break;

      // VehicleCreateRequestEvent: the spawn, whole.  The match-over latch, the sender's rep, the respawn teardown, the spawn-limit refusal
      // (a PlayerReadyEvent with its status word = 3), then the vehicle built from the loadout the player stored (the 0x457 select event), vetted against the
      // server's stat caps and the definition's permission bytes, owned, teamed, added to the manager, handed to the player's PSC and, in a saved
      // game, joined by the squad mates the campaign roster holds.  The client ghost manager's scope object comes last.
      case VehicleCreateRequestEventType:
      {
         if( endLatch )
            break;

         const VehicleCreateRequestEvent *cr = (const VehicleCreateRequestEvent *) event;
         PlayerRep *entry = findEntryById( cr->senderId );
         if( !entry )
            break;

         Vehicle *vehicle;

         if( entry->vehicle )
         {
            entry->vehicle->notifyPlayerRemoved();
            clearNotify( entry->vehicle );
            manager->unregisterObject( entry->vehicle );
            delete entry->vehicle;
            entry->vehicle = 0;
         }

         if( gServerSettings.spawnLimit && entry->spawnsUsed >= gServerSettings.spawnLimit )
         {
            PlayerReadyEvent *refusal = new PlayerReadyEvent( entry->id, entry->id, true );
            refusal->refusalCode = 3;
            manager->postCurrentEvent( refusal );
         }
         else
         {
            if( !entry->vehicleBlobSize || !entry->vehicleBlob )
               break;
            vehicle = loadClientVehicleBlob( entry->vehicleBlobSize, entry->vehicleBlob );   // stable build: type test, skin cut
            if( vehicle )
            {
               if( !updateVehicleStatValue( vehicle, (float) gServerSettings.maxTechLevel, gServerSettings.maxMass, gServerSettings.maxCombatValue ) )
                  delete vehicle;
               else
               {
                  VehicleDefinition *definition = ssVehicleDefRecord( vehicle->definitionId );
                  if( !definition || !definition->allowed || !definition->pilotable0D || definition->restricted )
                     delete vehicle;
                  else
                  {
                     vehicle->setOwnerClient( cr->senderId );
                     vehicle->setTeamMask( entry->team );
                     vehicle->setMaskBits( Vehicle::NetMaskCommon );
                     ( (Herc *) vehicle )->buildDisplayName();
                     vehicle->setSpawnFlag( !gCampaignRoster.saveGameLoaded ? cr->index : 0 );
                     entry->vehicle = vehicle;
                     manager->addObject( vehicle );
                     entry->psc->ssSetControlObject( vehicle );
                     deleteNotify( vehicle );
                     vehicle->setAiProfileAndReload( -1 );

                     if( gCampaignRoster.saveGameLoaded )
                     {
                        SimGroup *squad = dynamic_cast<SimGroup *>( manager->findObject( "PlayerSquad" ) );
                        if( squad )
                        {
                           manager->unregisterObject( squad );
                           delete squad;
                           squad = 0;
                        }

                        squad = new SimGroup;
                        manager->addObject( squad, "PlayerSquad" );
                        squad->addObject( vehicle );
                        vehicle->assignName( "player" );

                        VectorPtr<Vehicle *> mates;
                        Int32 slot;
                        for( slot = 1; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
                        {
                           const char *names[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ] = { "", "squadmate1", "squadmate2", "squadmate3" };
                           if( gCampaignRoster.pilots[ slot ] && gCampaignRoster.vehicles[ slot ].length )
                           {
                              Vehicle *mate = (Vehicle *) loadPersistentFromMemory( gCampaignRoster.vehicles[ slot ].length, gCampaignRoster.vehicles[ slot ].data );
                              manager->addObject( mate );
                              squad->addObject( mate );
                              mate->setTeamMask( entry->team );
                              mate->setMaskBits( Vehicle::NetMaskCommon );
                              ( (Herc *) mate )->buildDisplayName();
                              mate->setSpawnFlag( 0 );
                              mate->setAiProfileAndReload( gCampaignRoster.pilots[ slot ]->recordId );
                              mate->assignName( names[ slot ] );
                              mate->isCampaignSquadMate = 1;
                              mates.push_back( mate );
                              ForceScopeHandler::find( manager )->forceScope( mate, 1.0e31f );
                           }
                        }

                        Console->evaluate( "order(\"PlayerSquad\\\\Player\", MakeLeader, true);", false );
                        Console->evaluate( "order(\"PlayerSquad\", Formation, delta);", false );
                        for( slot = 0; slot < mates.size(); slot++ )
                        {
                           mates[ slot ]->dropToTerrainIfInFormation();
                           mates[ slot ]->getTaskController()->stamps.taskType = SSAiTaskOwner::AiTaskNone;
                        }
                     }

                     Net::PacketStream *connection = (Net::PacketStream *) manager->findObject( entry->id );
                     Net::GhostManager *ghosts = (Net::GhostManager *) connection->findObject( "GhostManager" );
                     ghosts->setScopeObject( vehicle );
                  }
               }
            }
         }
         break;
      }

      // ScoreInfoRequestEvent.
      case ScoreInfoRequestEventType:
      {
         const ScoreInfoRequestEvent *sr = (const ScoreInfoRequestEvent *) event;
         // A full request gets column headers before updated rows.
         if( sr->requestKind == 0 )
            sendScoreboardColumns( sr->clientId );
         sendUpdatedScoreboardRows( sr->clientId );
         break;
      }

      // The scoreboard column and row events, dropped while the intake is frozen.
      // The row event is dispatched through its persistent class to this receiver.
      case ScoreColumnInfoEventType:
         if( !boardFrozen )
         {
            const ScoreColumnInfoEvent *columns = (const ScoreColumnInfoEvent *) event;
            resizeScoreboardArrays( columns );
         }
         break;
      case ScoreRowInfoEventType:
         if( !boardFrozen )
         {
            const ScoreRowInfoEvent *row = (const ScoreRowInfoEvent *) event;
            copyScoreboardNamesForEvent( row );
         }
         break;

      // ServerPriorityMessageEvent.
      case ServerPriorityMessageEventType:
      {
         // The PlayerPacketStreamClient (object 0x27c) answers "this client is watching a recording" through its playback state: nothing is queued then.
         PlayerPacketStreamClient *psc = static_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
         if( psc && psc->ssIsPlaybackView() )
            break;
         const ServerPriorityMessageEvent *ev = (const ServerPriorityMessageEvent *) event;
         appendCopiedStringToVector( ev->text );
         showPriorityMessage();
         break;
      }

      // PreLoadEvent.
      case PreLoadEventType:
      {
         if( !Console->getBoolVariable( "$pref::preLoad", true ) )
            break;
         const PreLoadEvent *ev = (const PreLoadEvent *) event;
         SimPreLoadManager *pre = SimPreLoadManager::get( manager );
         if( !pre )
            break;

         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            // The server answers a request with one PreLoadEvent per preloaded file, then an empty one, all to the asker.
            Vector<const char *> list( 5 );
            pre->getPreLoadedList( list );
            PreLoadEvent *out;
            for( Int32 i = 0; i < list.size(); i++ )
            {
               out = new PreLoadEvent( manager->getId(), list[ i ] );
               out->address.set( PlayerManagerId, ev->managerId );
               manager->postCurrentEvent( out );
            }
            out = new PreLoadEvent( manager->getId(), "" );
            out->address.set( PlayerManagerId, ev->managerId );
            manager->postCurrentEvent( out );
         }
         else if( ev->name[ 0 ] )
            pre->preLoad( ev->name, true );
         else
            pre->preLoadDelayed();
         break;
      }

      // CDAudioCommandEvent.
      case CDAudioCommandEventType:
      {
         const CDAudioCommandEvent *ev = (const CDAudioCommandEvent *) event;
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            // The server keeps the cycle and sends the same command to every player.
            cdTrackCycle.clear();
            for( Int32 i = 0; i < ev->count; i++ )
               cdTrackCycle.push_back( ev->tracks[ i ] );
            for( Int32 i = 0; i < playerReps.size(); i++ )
            {
               PlayerRep *rep = playerReps[ i ];
               CDAudioCommandEvent *out = new CDAudioCommandEvent;
               out->command = ev->command;
               out->count   = ev->count;
               memcpy( out->tracks, ev->tracks, 0x100 );
               out->flags.set( SimEvent::Guaranteed );
               out->flags.set( SimEvent::Ordered );
               out->address.set( PlayerManagerId, rep->id );
               manager->postCurrentEvent( out );
            }
         }
         else
         {
            if( !Console->getBoolVariable( "$pref::CDAudioOn", true ) )
               return true;
            // The Starsiege Redbook controller plays the server's track cycle.
            CDAudio *redbook = dynamic_cast<CDAudio *>( manager->findObject( SimCdAudioObjectId ) );
            if( redbook )
               switch( ev->command )
               {
                  case CDAudioSetPlaylist:
                     redbook->setPlaylist( ev->count, (const UInt32 *) ev->tracks );
                     break;
                  case CDAudioStop:
                     redbook->stop();
                     break;
                  case CDAudioRestartPlaylist:
                     redbook->restartPlaylist();
                     break;
                  case CDAudioClearPlaylist:
                     redbook->clearPlaylist();
                     break;
               }
#line 7141
         }
         break;
      }

      default:
         return false;
   }

   return true;
}

// Show the front of the queue over whatever is on screen and keep the timer running while anything is queued.
// The canvas is not tested before getTopDialog: a world with no "simCanvas" crashes here, as in the original function.
//     queue empty -> nothing at all
//     top dialog absent or not 0x1adbc -> $Dlg::PriorityMesg = [0] ; dialog 0x1adbd when the HUD manager (0x28b) exists, else 0x1adbc
//     queue still non-empty (re-read) -> a 0x401 subtype 8 event at now + 0.1 to this manager
//@WRITTEN 0x00420d98 PlayerManager::showPriorityMessage
void PlayerManager::showPriorityMessage()
{
   if( priorityMessages.size() )                                                          {
      SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
      SimGui::Control *top = canvas->getTopDialog();
      if( !top || top->getTag() != IDDLG_PRIORITY_MESSAGE )
      {
         Console->setVariable( "$Dlg::PriorityMesg", priorityMessages[ 0 ] );
         if( manager->findObject( (SimObjectId) HudManagerId ) )
            canvas->onMessage( 0, IDDLG_PRIORITY_MESSAGE_HUD );
         else
            canvas->onMessage( 0, IDDLG_PRIORITY_MESSAGE );
      }
      if( priorityMessages.size() )
         SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, 8 );
   }
}

// The priority-message dialog was dismissed.  Drop the message it showed and, while any are
// left, show the next one a tenth of a second later.
//@ 0x00420ebc
void PlayerManager::showNextPriorityMessage()
{
   if( priorityMessages.size() )
   {
      popFrontOwnedArray();
      if( priorityMessages.size() )
         SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, SSMissionMsg_Priority );
   }
}

// The two latches an inline test reads together: not destroyed and not a preview vehicle.
static inline bool vehicleHasNoGate( Vehicle *v )
{
   return v->destructionState == 0 && v->previewMode == 0;
}

// The server's answer to a PlayerReadyEvent (0x456).  A ready request is judged against
// the loadout the player stored (the 0x457 select event): the spawn cap (refusal 3), a stored loadout that loads (2), the server's stat caps (2),
// the definition's permission bytes (4) and, with teams on, the team's combined caps (1).  The ready flag is then set on the player's rep and the
// mission started: with drop-in allowed a ready player with a vehicle that is neither destroyed nor in preview gets a PlayerResumeEvent (0x462), everyone
// else the start hook; without drop-in, the hook runs for every client once all are ready and the clock is armed.  Last, every client is told
// the outcome in a PlayerReadyEvent whose status word carries the refusal code.
//@WRITTEN 0x00420f60 PlayerManager::handleTargetedVehicleEvent
void PlayerManager::handleTargetedVehicleEvent( const PlayerReadyEvent *event )
{
   Int32 i;
   VehicleDefinition *definition;
   PlayerRep *rep = findEntryById( event->playerId );
   Int32 result = 0;
   if( !rep )
      return;

   bool ready = event->ready;
   if( ready && gServerSettings.spawnLimit && rep->spawnsUsed >= gServerSettings.spawnLimit )
   {
      result = 3;
      ready = false;
   }
   if( ready && ( !rep->vehicleBlobSize || !rep->vehicleBlob ) )
   {
      result = 2;
      ready = false;
   }
   if( ready )
   {
      Vehicle *vehicle = loadClientVehicleBlob( rep->vehicleBlobSize, rep->vehicleBlob );   // stable build: type test
      if( !vehicle )
      {
         result = 2;
         ready = false;
      }
      else
      {
         if( !updateVehicleStatValue( vehicle, (float) gServerSettings.maxTechLevel, gServerSettings.maxMass, gServerSettings.maxCombatValue ) )
         {
            result = 2;
            ready = false;
         }
         else
         {
            definition = ssVehicleDefRecord( vehicle->definitionId );
            if( !definition || !definition->allowed || !definition->pilotable0D || definition->restricted )
            {
               result = 4;
               ready = false;
            }
         }

         if( ready && gServerSettings.teamsEnabled && ( gServerSettings.teamCombatCap != 0.0f || gServerSettings.teamMassCap != 0.0f ) )
         {
            float combatTotal = 0.0f;
            float massTotal = 0.0f;
            for( i = 0; i < playerReps.size(); i++ )
            {
               if( playerReps[ i ]->id != rep->id && playerReps[ i ]->team == rep->team )
               {
                  if( playerReps[ i ]->vehicleBlobSize && playerReps[ i ]->vehicleBlob )
                  {
                     Vehicle *mate = (Vehicle *) loadPersistentFromMemory( playerReps[ i ]->vehicleBlobSize, playerReps[ i ]->vehicleBlob );
                     if( mate )
                     {
                        combatTotal += mate->totalCombatValue;
                        massTotal += mate->totalMass;
                        delete mate;
                     }
                  }
               }
            }
            if( !vehicle->statsFitCaps( gServerSettings.teamMassCap, massTotal, gServerSettings.teamCombatCap, combatTotal ) )
            {
               result = 1;
               ready = false;
            }
         }
      }
      delete vehicle;
   }

   bool allReady = true;
   bool dropInArm = false;
   for( i = 0; i < playerReps.size(); i++ )
   {
      if( playerReps[ i ]->id == event->playerId )
      {
         playerReps[ i ]->ready = ready;
         if( gServerSettings.dropInAllowed )
         {
            if( playerReps[ i ]->ready )
            {
               dropInArm = !missionStarted;
               if( playerReps[ i ]->vehicle && vehicleHasNoGate( playerReps[ i ]->vehicle ) )
               {
                  PlayerResumeEvent *resume = new PlayerResumeEvent( playerReps[ i ]->id );
                  manager->postCurrentEvent( resume );
               }
               else
                  invokeOnMissionStart( this, playerReps[ i ]->id );
            }
         }
         else if( playerReps[ i ]->ready && missionStarted )
         {
            if( playerReps[ i ]->vehicle && vehicleHasNoGate( playerReps[ i ]->vehicle ) )
            {
               PlayerResumeEvent *resume = new PlayerResumeEvent( playerReps[ i ]->id );
               manager->postCurrentEvent( resume );
            }
            else
               invokeOnMissionStart( this, playerReps[ i ]->id );
         }
      }
      if( !playerReps[ i ]->ready )
         allReady = false;
   }

   bool arm = false;
   if( gServerSettings.dropInAllowed )
      arm = dropInArm;
   else if( allReady && !missionStarted )
   {
      arm = true;
      for( i = 0; i < playerReps.size(); i++ )
         invokeOnMissionStart( this, playerReps[ i ]->id );
   }
   if( arm )
      scheduleNextRoundTimer();

   for( i = 0; i < playerReps.size(); i++ )
   {
      PlayerRep *client = playerReps[ i ];
      PlayerReadyEvent *reply = new PlayerReadyEvent( client->id, event->playerId, ready );
      reply->refusalCode = result;
      manager->postCurrentEvent( reply );
   }
}

// The campaign's player vehicle (roster slot 0) goes to the server, then the ready flag.
//@WRITTEN 0x00421548 reapplySavedDepotVehicle
void reapplySavedDepotVehicle(PlayerManager *pm)
{
   pm->postPlayerSelectVehicleEventFromDepot(gCampaignRoster.vehicles[SS_CAMPAIGN_PLAYER_SLOT].data, gCampaignRoster.vehicles[SS_CAMPAIGN_PLAYER_SLOT].length);
   postEventToPeerManager(pm, true);
}

// After a campaign mission: each squad slot whose pilot is still active has its vehicle read back from the
// mission's PlayerSquad group into the roster snapshot; every other slot is emptied.
//@WRITTEN 0x0042156c pruneDeadSquadPlayers
void pruneDeadSquadPlayers()
{
   SimManager *manager = SimGame::get()->getManager( SimGame::SERVER );

   for( Int32 i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
   {
      if( gCampaignRoster.pilots[ i ] && gCampaignRoster.pilots[ i ]->active )
      {
         const char *names[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ] =
            { "PlayerSquad\\player", "PlayerSquad\\squadmate1", "PlayerSquad\\squadmate2", "PlayerSquad\\squadmate3" };
         Vehicle *vehicle = dynamic_cast<Vehicle *>( manager->findObject( names[ i ] ) );
         if( vehicle )
         {
            vehicle->clearInvalidLoadoutSlots();
            replaceCampaignVehicleSnapshot( &gCampaignRoster.dirty, i, vehicle );
         }
         else
         {
            gCampaignRoster.pilots[ i ]->active = 0;
            gCampaignRoster.pilots[ i ] = 0;
            freeCampaignVehicleSnapshot( &gCampaignRoster.dirty, i );
         }
      }
      else
      {
         gCampaignRoster.pilots[ i ] = 0;
         freeCampaignVehicleSnapshot( &gCampaignRoster.dirty, i );
      }
   }
}

//@WRITTEN 0x0042163c PlayerManager::postPlayerSelectVehicleEventFromDepot
void PlayerManager::postPlayerSelectVehicleEventFromDepot(const void *blob, long len)
{
   PlayerSelectVehicleEvent *ev = new PlayerSelectVehicleEvent(ServerManagerId, getManager()->getId(), blob, len);
   getManager()->postCurrentEvent(ev);
}

// The client tells the server the name, squad and team it wants.
//@ 0x0042167c
void PlayerManager::sendPlayerInfo( const char *name, const char *squad, Int32 team )
{
   Console->printf( "sending player info 1 packet" );
   PlayerInfoEvent *ev = new PlayerInfoEvent( ServerManagerId, manager->getId(), name, squad, team );
   manager->postCurrentEvent( ev );
}

// PlayerSuicideEvent: new PlayerSuicideEvent( manager->getId() ), posted through the manager's postCurrentEvent.
// The null test after operator new posts the null result rather than skipping the post.  The named
// local is needed: passing the new-expression straight to the call
// compiles differently.
//@WRITTEN 0x004216e0 PlayerManager::postSuicideEvent
void PlayerManager::postSuicideEvent()
{
   PlayerSuicideEvent *ev = new PlayerSuicideEvent( manager->getId() );
   manager->postCurrentEvent( ev );
}

// The server returned a client to the wait room.  Client only: the canvas ("simCanvas"), its delegate cast to
// WaitRoomDelegate; with no wait room open, a refusal code 3 for the local player evaluates GoToShellRes(),
// shows IDGUI_WAIT_ROOM, and
// focuses the tab of the new delegate (not tested for NULL).  With a wait room: the row is updated and the
// controls refreshed.
//@WRITTEN 0x0042177c PlayerManager::forceReturnToShell
void PlayerManager::forceReturnToShell( Int32 clientId, Int32 code )
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( !waitRoom && code == 3 && manager->getId() == clientId )
   {
      Console->evaluate( "GoToShellRes();", true );
      canvas->onMessage( 0, IDGUI_WAIT_ROOM );
      waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
      waitRoom->focusControlByTag( IDSTR_TAB_SCOREBOARD );
   }
   if( waitRoom )
   {
      waitRoom->updatePlayerListEntry( clientId, code );
      waitRoom->populateShellScreenControls( clientId );
   }
}

// Refresh the wait-room controls for one client (a server returns at once).
//@WRITTEN 0x0042187c PlayerManager::populateWaitRoomForClient
void PlayerManager::populateWaitRoomForClient( Int32 clientId )
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( waitRoom )
      waitRoom->populateShellScreenControls( clientId );
}

// The five PlayerManager wait-room wrappers all open the same way, including the missing null test on the canvas
// (a world with no "simCanvas" faults here):
//     if( manager->isServer() ) return ;   canvas = findObject( "simCanvas" ) ;   delegate = canvas->getDelegate() ;
//     waitRoom = dynamic_cast< SimGui::WaitRoomDelegate * >( delegate ) ;   if( waitRoom ) ...

// The original C++ spelling is unknown; this body refreshes the added player's wait-room row and selected vehicle.
//@WRITTEN 0x004218e8 PlayerManager::refreshWaitRoomForAddedPlayer
void PlayerManager::refreshWaitRoomForAddedPlayer( Int32 clientId )
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( waitRoom )
   {
      waitRoom->populateWaitRoomEntry( clientId );
      waitRoom->waitRoomShowVehicleForClient( clientId );
   }
}

// Drop a client's wait-room row (a server returns at once).
//@WRITTEN 0x00421960 PlayerManager::removeWaitRoomEntryForClient
void PlayerManager::removeWaitRoomEntryForClient( Int32 clientId )
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( waitRoom )
      waitRoom->removeWaitRoomEntry( clientId );
}
// Client only.  findObject( "simCanvas" ) is a static downcast (SimGui::Canvas -> SimCanvas ->
// { GWCanvas, SimObject }, the SimObject subobject sitting 0x150 into the derived object), then a
// dynamic_cast of the delegate to WaitRoomDelegate.  There is no null check on the canvas: a world
// with no "simCanvas" object faults here in the original game.
//@WRITTEN 0x004219cc PlayerManager::clientRefreshWaitRoomVehiclePanel
void PlayerManager::clientRefreshWaitRoomVehiclePanel( Int32 clientId )
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );

   // A canvas showing anything other than the waiting room does nothing, which makes this safe to
   // call unconditionally from the selection handler.
   if( waitRoom != 0 )
      waitRoom->waitRoomShowVehicleForClient( clientId );
}

// Clear the wait room's server info (a server returns at once).
//@WRITTEN 0x00421a38 PlayerManager::clearWaitRoomIfClient
void PlayerManager::clearWaitRoomIfClient()
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( waitRoom )
      waitRoom->clearWaitRoomServerInfo();
}

// Hands the stored game-info string to the wait room, which expands it into its description panel.
//@WRITTEN 0x00421a9c PlayerManager::loadWaitRoomIfClient
void PlayerManager::loadWaitRoomIfClient()
{
   if( manager->isServer() )
      return;
   SimGui::Canvas *canvas = static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );
   SimGui::WaitRoomDelegate *waitRoom = dynamic_cast<SimGui::WaitRoomDelegate *>( canvas->getDelegate() );
   if( waitRoom )
      waitRoom->load( gameInfo );
}

// The owner id goes in through Vehicle::setOwnerClient rather than a direct store.
//@WRITTEN 0x00421b04 handlePlayerVehicleSelect
void handlePlayerVehicleSelect(PlayerManager *pm, void *blob, size_t blobLen, long clientId)
{
   PlayerRep *entry = pm->findEntryById(clientId);
   if(entry)
   {
      entry->vehicleBlobSize = 0;
      delete[] entry->vehicleBlob;
      entry->vehicleBlob = 0;
      if(blobLen != 0)
      {
         Vehicle *vehicle = loadClientVehicleBlob(blobLen, blob);   // stable build: type test
         if(vehicle)
         {
            entry->selectedVehicleDefinitionId = vehicle->definitionId;
            delete vehicle;
            vehicle = NULL;
            if(pm->getManager()->isServer() && gServerSettings.vehicleReserialise)
            {
               VehicleDefinition *definition = ssVehicleDefRecord( entry->selectedVehicleDefinitionId );
               HercDefinition *hercDefinition = dynamic_cast<HercDefinition *>( definition );
               TankDefinition *tankDefinition = dynamic_cast<TankDefinition *>( definition );
               if( hercDefinition )
                  vehicle = new Herc( hercDefinition->definitionId, 0 );
               else if( tankDefinition )
                  vehicle = new Tank( tankDefinition->definitionId, 0 );
               if( vehicle )
               {
                  vehicle->previewMode = 1;
                  vehicle->displayOnly = 1;
                  vehicle->setAiProfileAndReload( -1 );
                  vehicle->setOwnerClient( pm->getManager()->getId() );
                  pm->getManager()->addObject( vehicle );
                  stripDisallowedLoadout( pm->getManager(), vehicle, true );
                  Int32 filteredLength;
                  serializePersistentToMemory( vehicle, (UInt8 **) &entry->vehicleBlob, &filteredLength );
                  entry->vehicleBlobSize = filteredLength;
                  pm->getManager()->deleteObject( vehicle );
               }
            }
            else
            {
               entry->vehicleBlobSize = blobLen;
               entry->vehicleBlob = new char[blobLen];
               memcpy(entry->vehicleBlob, blob, blobLen);
            }
         }
      }
      if(pm->getManager()->isServer())
      {
         for(int i = 0; i < pm->playerReps.size(); i++)
         {
            PlayerRep *rep = pm->playerReps[i];
            PlayerSelectVehicleEvent *ev = new PlayerSelectVehicleEvent(rep->id, entry->id, entry->vehicleBlob, entry->vehicleBlobSize);
            pm->getManager()->postCurrentEvent(ev);
         }
      }
      else
      {
         pm->clientRefreshWaitRoomVehiclePanel( entry->id );
      }
   }
}

// onDeleteNotify.  Clears the first rep whose vehicle is the object and returns; it does
// not chain to SimObject::onDeleteNotify.  The one deleteNotify the manager makes is the spawn's, so
// the notices it receives are its players' vehicles.
//@WRITTEN 0x00421d70 PlayerManager::onDeleteNotify
void PlayerManager::onDeleteNotify( SimObject *object )
{
   for( int i = 0; i < playerReps.size(); i++ )
      if( object == playerReps[ i ]->vehicle )
      {
         playerReps[ i ]->vehicle = 0;
         return;
      }
}

// postMissionStatusMessage( killerId, victimId ).  The victim's rep gets a death and a spawn used
// (its client id is a placeholder until the rep is found).  No killer rep: straight to the limits.
// killerId == victimId prints the suicide text and books no kill; otherwise the inline team test (the victim's team
// mask against the killer rep's) decides: friendly -> kills-- and the team-kill text, else kills++ and the kill text.
// Frag limit reached by the killer: "killer reached N frags" to everyone, then endMission.  Spawn limit: with
// teams, at most one team still has a player under the limit; without, all but one player are out (the
// single-player case needs the one); then the spawn-limit text and endMission.
// The friendly half of the inline team test: a zero mask on either side is not friendly.
static inline bool maskTeamsFriendly( UInt8 mine, UInt8 theirs )
{
   if( mine == 0 || theirs == 0 )
      return false;
   return ( g_ssTeamHostility[ bitMaskToIndex( mine ) ] & theirs ) == 0;
}

//@WRITTEN 0x00421da4 PlayerManager::postMissionStatusMessage
void PlayerManager::postMissionStatusMessage( Int32 killerId, Int32 victimId )
{
   UInt8 victimTeam = 0;
   Int32 victimRepId = 0x800;

   Vehicle *victim = dynamic_cast<Vehicle *>( getManager()->findObject( victimId ) );
   if( victim )
   {
      victimTeam = (UInt8) victim->team;
      PlayerRep *victimRep = findEntryByVehicle( victim );
      if( victimRep )
      {
         victimRepId = victimRep->id;
         victimRep->deaths++;
         victimRep->spawnsUsed++;
      }
   }

   const char *killerName = 0;
   PlayerRep  *killerRep  = 0;
   Vehicle *killer = dynamic_cast<Vehicle *>( getManager()->findObject( killerId ) );
   if( killer )
   {
      killerName = killer->getDisplayName( -1 );
      killerRep  = findEntryByVehicle( killer );
   }

   if( killerRep )
   {
      if( killerId == victimId )
      {
         Console->printf( "%s %d %d", SimTagDictionary::getString( IDSTR_CONSOLE_KILL ), killerRep->id, victimRepId );
      }
      else if( !maskTeamsFriendly( victimTeam, killerRep->team ) )
      {
         killerRep->kills++;
         Console->printf( "%s %d %d", SimTagDictionary::getString( IDSTR_CONSOLE_KILL ), killerRep->id, victimRepId );
      }
      else
      {
         killerRep->kills--;
         Console->printf( "%s %d %d", SimTagDictionary::getString( IDSTR_CONSOLE_TEAMKILL ), killerRep->id, victimRepId );
      }
   }

   if( gServerSettings.fragLimit && killerRep && gServerSettings.fragLimit <= killerRep->kills )
   {
      if( killerName == 0 )
         killerName = SimTagDictionary::getString( IDSTR_UNKNOWN );
      char text[ 256 ];
      sprintf( text, SimTagDictionary::getString( getManager(), IDSTR_FRAG_LIMIT_REACHED ), killerName, killerRep->kills );
      ssPostChatMessage( getManager(), 0xf, 0, text, 0, 0.0f );
      endMission();
   }

   if( gServerSettings.spawnLimit && playerReps.size() )
   {
      Int32 outCount = 0;
      bool  over = false;
      if( gServerSettings.teamsEnabled )
      {
         Int32 teamsLeft[ 4 ] = { 1, 1, 1, 1 };
         Int32 i;
         for( i = 0; i < playerReps.size(); i++ )
         {
            if( playerReps[ i ]->spawnsUsed < gServerSettings.spawnLimit )
            {
               Int32 t = bitMaskToIndex( playerReps[ i ]->team );
               if( t >= 0 && t <= 3 )
                  teamsLeft[ t ] = 0;
            }
         }
         Int32 left = 0;
         for( i = 0; i < 4; i++ )
            if( teamsLeft[ i ] == 0 )
               left++;
         if( left <= 1 )
            over = true;
      }
      else
      {
         for( Int32 j = 0; j < playerReps.size(); j++ )
            if( playerReps[ j ]->spawnsUsed >= gServerSettings.spawnLimit )
               outCount++;
         if( playerReps.size() == 1 && outCount )
            over = true;
         else if( playerReps.size() > 1 && outCount >= playerReps.size() - 1 )
            over = true;
      }

      if( over )
      {
         ssPostChatMessage( getManager(), 0xf, 0, SimTagDictionary::getString( getManager(), IDSTR_SPAWN_LIMIT_REACHED ), 0, 0.0f );
         endMission();
      }
   }
}

// printPlayerList: a header line, then one line per rep: id, name, team tag string, kills, deaths, ping.
const char *maskToTagString( UInt8 mask, SimManager * );

//@WRITTEN 0x004220f8 PlayerManager::printPlayerList
void PlayerManager::printPlayerList()
{
   Console->printf( "Id Name Team Kills Deaths Ping" );
   for( int i = 0; i < playerReps.size(); i++ )
   {
      PlayerRep *rep = playerReps[ i ];
      Console->printf( "%d %-25s %-25s %3d %3d %3d", rep->id, rep->name,
                       maskToTagString( rep->team, manager ),
                       rep->kills, rep->deaths, rep->ping );
   }
}

// notifyAllPlayersMissionEnd: posts a MissionEndNotifyEvent( rep->id, msg ) for every rep.
// Its one caller is the notifyMissionEnd console arm (esBasePlugin.cpp).
//@WRITTEN 0x0042216c PlayerManager::notifyAllPlayersMissionEnd
void PlayerManager::notifyAllPlayersMissionEnd( const char *msg )
{
   for( int i = 0; i < playerReps.size(); i++ )
   {
      PlayerRep *rep = playerReps[i];
      MissionEndNotifyEvent *ev = new MissionEndNotifyEvent( rep->id, msg );
      manager->postCurrentEvent( ev );
   }
}

// storeManagerString: a loaded save game clears the game-info string; otherwise it is copied
// (0x3ff bytes) and, on the server, posted to every rep as a GameInfoEvent, on a client handed to the wait room.
// Its caller is setGameInfo's arm (esBasePlugin.cpp).
//@WRITTEN 0x004221c0 PlayerManager::storeManagerString
void PlayerManager::storeManagerString( const char *info )
{
   if( gCampaignRoster.saveGameLoaded )
   {
      gameInfo[ 0 ] = 0;
      return;
   }
   if( info )
   {
      strncpy( gameInfo, info, sizeof( gameInfo ) - 1 );
      gameInfo[ sizeof( gameInfo ) - 1 ] = 0;
   }
   else
      gameInfo[ 0 ] = 0;

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
   {
      for( int i = 0; i < playerReps.size(); i++ )
      {
         PlayerRep *rep = playerReps[ i ];
         GameInfoEvent *ev = new GameInfoEvent( rep->id, gameInfo );
         manager->postCurrentEvent( ev );
      }
   }
   else
   {
      loadWaitRoomIfClient();
   }
}

//=============================================================================================
// GameStatusEvent, PlayerResumeEvent -- getClass only; pack/unpack are SimEvent's.

// getClass returns &GameStatusEvent::t, and a recorded or live Starsiege stream
// carries this event (PlayerManager::processEvent), so Persistent::create builds this class.
//@WRITTEN 0x0042231c GameStatusEvent::getClass
IMPLEMENT_PERSISTENT_TAG( GameStatusEvent, GameStatusEventType );

// PlayerResumeEvent.  getClass is the macro's.
//@WRITTEN 0x00422324 PlayerResumeEvent::getClass
IMPLEMENT_PERSISTENT_TAG( PlayerResumeEvent, PlayerResumeEventType );

// stable build: GameStatusEvent and PlayerResumeEvent carry only the base addressing; only a server sends them
// (GameStatus at the mission start, PlayerResume to a rep).  At a server, GameStatus would set missionStarted and
// PlayerResume would reach an ActionCoordinator a dedicated server lacks; a server refuses both, as SimMessageEvent.
void GameStatusEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   if( !verifyNotServer( manager ) )
      return;
   SimEvent::unpack( manager, ps, bstream );
}

void PlayerResumeEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   if( !verifyNotServer( manager ) )
      return;
   SimEvent::unpack( manager, ps, bstream );
}



// stable build: bounded reads for the event unpackers.  The retail unpackers read a length from the packet and
// copy that many bytes into a fixed field (a length byte above 63 overruns a 64-byte name; an Int32 length
// overruns whatever it names).  readBoundedText keeps the stream in step (the whole length is consumed through a
// stack buffer) and stores at most cap-1 characters, NUL-terminated; a valid peer never sends more, so nothing
// changes for valid packets.  readBoundedBytes is the Int32-length form: a length outside 0..cap is dropped (0 is
// returned, nothing stored; the bytes are skipped through BitStream::skipBytes so the rest of the packet is read in
// step, and a negative or too long length sets the stream's error flag and ends the reads), which only a malformed
// or hostile packet produces.  Evidence: the Kingdom of Kronos 1.50 Modern Client page ("Server Packet Unpack
// Safeguards", item (b)), not kronosfix.txt.
static void readBoundedText( BitStream *bstream, UInt8 len, char *dst, int cap )
{
   char tmp[ 256 ];
   bstream->read( len, tmp );
   int n = len;
   if( n > cap - 1 )
      n = cap - 1;
   memcpy( dst, tmp, n );
   dst[ n ] = 0;
}

static Int32 readBoundedBytes( BitStream *bstream, Int32 len, void *dst, Int32 cap )
{
   if( len < 0 || len > cap )
   {
      bstream->skipBytes( len );
      return 0;
   }
   if( len )
      bstream->read( len, dst );
   return len;
}
#line 7782

//=============================================================================================
// ServerPriorityMessageEvent.
//@WRITTEN 0x0042232c ServerPriorityMessageEvent::getClass
IMPLEMENT_PERSISTENT_TAG( ServerPriorityMessageEvent, ServerPriorityMessageEventType );

// SimEvent::unpack; read(1, &len); read(len, text); text[len] = 0.
//@WRITTEN 0x00422334 ServerPriorityMessageEvent::unpack
void ServerPriorityMessageEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends ServerPriorityMessageEvent (PlayerManager.cpp, to each rep); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 7792
   SimEvent::unpack( manager, ps, bstream );
   UInt8 len;
   bstream->read( &len );
   readBoundedText( bstream, len, text, sizeof( text ) );
#line 7797
}

// SimEvent::pack; len = strlen(text) as a BYTE; write(len); write(len, text).
// No terminator on the wire -- the unpack above writes it.
//@WRITTEN 0x00422388 ServerPriorityMessageEvent::pack
void ServerPriorityMessageEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   UInt8 len = strlen( text );
   bstream->write( len );
   bstream->write( len, text );
}


//=============================================================================================
// MissionEndNotifyEvent.

IMPLEMENT_PERSISTENT_TAG( MissionEndNotifyEvent, MissionEndNotifyEventType );

// The destination manager id and the message are the parameters.  The length is a BYTE; when it
// is zero nothing is stored into `message` -- the constructor leaves it as it found it,
// and that is transcribed, not repaired.
// The copy is the inline strcpy.
//@WRITTEN 0x004223ec MissionEndNotifyEvent::MissionEndNotifyEvent
MissionEndNotifyEvent::MissionEndNotifyEvent( Int32 managerId, const char *msg )
{
   type = MissionEndNotifyEventType;
   flags.set( Guaranteed );
   flags.set( Ordered );
   message = 0; UInt8 len = msg ? min( (int) strlen( msg ), 255 ) : 0;   // stable build: the length is one byte
   if( len )
   {
      message = new char[ len + 1 ];
      strncpy( message, msg, len ); message[ len ] = 0;
   }
   address.set( PlayerManagerId, managerId );
}

// SimEvent::unpack; read(1, &len); if( len ) { new char[len+1]; read(len); NUL }.
//@WRITTEN 0x0042249c MissionEndNotifyEvent::unpack
void MissionEndNotifyEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends MissionEndNotifyEvent (the mission end, to each rep; a dedicated server has no canvas for the arm); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 7839
   SimEvent::unpack( manager, ps, bstream );
   UInt8 len;
   bstream->read( &len );
   if( len )
   {
      message = new char[ len + 1 ];
      bstream->read( len, message );
      message[ len ] = 0;
   }
}

// SimEvent::pack; len = message ? strlen(message) : 0, as a BYTE; write(len);
// if( len ) write(len, message).  The two halves agree bit for bit: 8 + 8*len.
//@WRITTEN 0x0042250c MissionEndNotifyEvent::pack
void MissionEndNotifyEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   UInt8 len = message ? strlen( message ) : 0;
   bstream->write( len );
   if( len )
      bstream->write( len, message );
}


//=============================================================================================
// VehicleCreateRequestEvent -- its pack and unpack are in ssJoinEvents.cpp.
IMPLEMENT_PERSISTENT_TAG( VehicleCreateRequestEvent, VehicleCreateRequestEventType );

//@WRITTEN 0x0042257c VehicleCreateRequestEvent::unpack
void VehicleCreateRequestEvent::unpack( SimManager *, Net::PacketStream *ps, BitStream *bstream )
{
   index    = ( (Int32) bstream->readInt( 8 ) ) - 2;
   senderId = (Int32) ps->getId();
   address.set( PlayerManagerId, ServerManagerId );
}

void VehicleCreateRequestEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   // No SimEvent::pack.  Every other event in this file opens with the base addressing; this one
   // does not, and adding it would put 12 to 34 extra bits in front of the byte, so the server would
   // read a different event.
   bstream->writeInt( index + 2, 8 );
}


//=============================================================================================
// PlayerSuicideEvent.
IMPLEMENT_PERSISTENT_TAG( PlayerSuicideEvent, PlayerSuicideEventType );

// SimEvent::unpack; read(4, &senderManagerId).
//@WRITTEN 0x004225e0 PlayerSuicideEvent::unpack
void PlayerSuicideEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &senderManagerId );
   // stable build: a stock client sends its own manager id here (postSuicideEvent; the arm destroys the vehicle of the rep it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && senderManagerId != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 7894
}

// SimEvent::pack; write(4, &senderManagerId): 32 bits.
//@WRITTEN 0x00422614 PlayerSuicideEvent::pack
void PlayerSuicideEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->write( senderManagerId );
}


//=============================================================================================
// PlayerSelectVehicleEvent -- its members are in ssJoinEvents.cpp.
IMPLEMENT_PERSISTENT_TAG( PlayerSelectVehicleEvent, PlayerSelectVehicleEventType );

//@WRITTEN 0x00422654 PlayerSelectVehicleEvent::PlayerSelectVehicleEvent
PlayerSelectVehicleEvent::PlayerSelectVehicleEvent( Int32 managerId, Int32 ctx,
                                                  const void *src, Int32 len )
{
   type = PlayerSelectVehicleEventType;
   if( !len || !src )
   {
      payloadLen = 0;
      payload = 0;
   }
   else
   {
      payloadLen = len;
      payload = new UInt8[ len ];
      memcpy( payload, src, len );
   }
   context = ctx;
   flags.set( SimEvent::Guaranteed );
   flags.set( SimEvent::Ordered );
   address.set( PlayerManagerId, managerId );
}

//@WRITTEN 0x004226fc postPlayerSelectVehicleEvent
void postPlayerSelectVehicleEvent(SimManager *manager, long toId, long clientId, const void *blob, long len)
{
   // PlayerSelectVehicleEvent hard-codes the PlayerManager object
   // and takes the peer manager id separately.
   PlayerSelectVehicleEvent *ev = new PlayerSelectVehicleEvent(toId, clientId, blob, len);
   manager->postCurrentEvent(ev);
}

//@WRITTEN 0x00422744 PlayerSelectVehicleEvent::unpack
void PlayerSelectVehicleEvent::unpack( SimManager *manager, Net::PacketStream *ps,
                                      BitStream *bstream )
{
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &context );
   // stable build: a stock client sends its own manager id here (postPlayerSelectVehicleEventFromDepot; the arm stores the loadout of the rep it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && context != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 7946
   if( bstream->readFlag() )
   {
      payloadLen = bstream->readInt( 8 );
      payload = new UInt8[ payloadLen ];
      bstream->read( payloadLen, payload );
   }
}

//@WRITTEN 0x004227e8 PlayerSelectVehicleEvent::pack
void PlayerSelectVehicleEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   Int32 contextCopy = context;
   bstream->write( 4, &contextCopy );
   if( bstream->writeFlag( payloadLen != 0 ) )
   {
      bstream->writeInt( payloadLen, 8 );
      bstream->write( payloadLen, payload );
   }
}


//=============================================================================================
// MissionInfoEvent.

IMPLEMENT_PERSISTENT_TAG( MissionInfoEvent, MissionInfoEventType );

// The name is "" when null.
//@WRITTEN 0x00422864 MissionInfoEvent::MissionInfoEvent
MissionInfoEvent::MissionInfoEvent( Int32 managerId, const char *name )
{
   type = MissionInfoEventType;
   strncpy( missionName, name ? name : "", sizeof( missionName ) - 1 );
   missionName[ sizeof( missionName ) - 1 ] = 0;
   flags.set( Guaranteed );
   flags.set( Ordered );
   address.set( PlayerManagerId, managerId );
}

// SimEvent::unpack; read(1, &len); read(len, missionName); missionName[len] = 0.
//@WRITTEN 0x004228dc MissionInfoEvent::unpack
void MissionInfoEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends MissionInfoEvent (to the joining rep; at a server it would rename the mission); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 7989
   SimEvent::unpack( manager, ps, bstream );
   UInt8 len;
   bstream->read( &len );
   readBoundedText( bstream, len, missionName, sizeof( missionName ) );
#line 7994
}

// SimEvent::pack; len = strlen(missionName) as a BYTE; write(len); write(len, name).
//@WRITTEN 0x00422930 MissionInfoEvent::pack
void MissionInfoEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   UInt8 len = strlen( missionName );
   bstream->write( len );
   bstream->write( len, missionName );
}


//=============================================================================================
// PlayerInfoEvent.

// getClass returns &PlayerInfoEvent::t, so Persistent::create builds this class.
//@WRITTEN 0x0042298c PlayerInfoEvent::getClass
IMPLEMENT_PERSISTENT_TAG( PlayerInfoEvent, PlayerInfoEventType );

// The two "" defaults are two literals, as two separate string constants in the source give.
//@WRITTEN 0x00422994 PlayerInfoEvent::PlayerInfoEvent
PlayerInfoEvent::PlayerInfoEvent( Int32 managerId, Int32 id, const char *nm, const char *sq, UInt8 tm )
{
   type = PlayerInfoEventType;
   team = tm;
   playerId = id;
   strncpy( name, nm ? nm : "", sizeof( name ) - 1 );
   name[ sizeof( name ) - 1 ] = 0;
   strncpy( squad, sq ? sq : "", sizeof( squad ) - 1 );
   squad[ sizeof( squad ) - 1 ] = 0;
   flags.set( Guaranteed );
   flags.set( Ordered );
   address.set( PlayerManagerId, managerId );
}

// SimEvent::unpack; read(4, &playerId); read(1, &len); read(len, name); NUL;
// read(1, &len); read(len, squad); NUL; read(1, &team).
//@WRITTEN 0x00422a4c PlayerInfoEvent::unpack
void PlayerInfoEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &playerId );
   // stable build: a stock client sends its own manager id here (sendPlayerInfo; the arm sets the squad and team of the rep it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && playerId != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 8037
   UInt8 len;
   bstream->read( &len );
   readBoundedText( bstream, len, name, sizeof( name ) );
#line 8041
   bstream->read( &len );
   readBoundedText( bstream, len, squad, sizeof( squad ) );
#line 8044
   bstream->read( &team );
}

// The mirror -- write(playerId); byte len + name; byte len + squad; write(team).
//@WRITTEN 0x00422af0 PlayerInfoEvent::pack
void PlayerInfoEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->write( playerId );
   UInt8 len = strlen( name );
   bstream->write( len );
   bstream->write( len, name );
   len = strlen( squad );
   bstream->write( len );
   bstream->write( len, squad );
   bstream->write( team );
}


//=============================================================================================
// PlayerAddEvent and PlayerRemoveEvent; their members are in
// ssPlayerAddEvent.cpp and PlayerManager.cpp.
IMPLEMENT_PERSISTENT_TAG( PlayerAddEvent, PlayerAddEventType );

// The constructor: type 0x44d, flags Guaranteed and Ordered set as two separate ORs.
// sourceManagerId is not recovered: nothing here writes it, and pack does not send it.
//@WRITTEN 0x00422bb8 PlayerAddEvent::PlayerAddEvent
PlayerAddEvent::PlayerAddEvent()
{
   type = PlayerAddEventType;
   flags.set( SimEvent::Guaranteed );
   flags.set( SimEvent::Ordered );
   // The original constructor leaves the payload uninitialised (the builder, or unpack, overwrites all of it); so does this one.
}

// Build the announcement and post it to destManagerId.  The name and squad copies are
// Borland's inline strcpy with no length; that is safe because every source and destination field is
// a fixed 64 bytes terminated at its last byte.  The fields shift by four on the way in (kills and
// deaths move down one field, the team-mask byte moves to the end), so the event is
// not a prefix of the record and must not be written as a memcpy of one.  The post is postCurrentEvent
// (the event's time is the current time).
//@WRITTEN 0x00422bf4 postPlayerAddEvent
void postPlayerAddEvent( SimManager      *manager,
                           const PlayerRep *src,
                           Int32            destManagerId )
{
   PlayerAddEvent *ev = new PlayerAddEvent;       // original skips only the constructor on a null allocation

   ev->clientId = src->id;

   // Original: two inline strcpy's, no length.
   strcpy( ev->name, src->name );
   strcpy( ev->squad, src->squad );

   ev->kills    = src->kills;
   ev->deaths   = src->deaths;
   ev->teamMask = src->team;

   ev->address.objectId  = (SimObjectId) PlayerManagerId;
   ev->address.managerId = destManagerId;

   manager->postCurrentEvent( ev );               // original manager->vtbl[0x54]

}

// pack.  No base SimEvent::pack: there is no addressing on the wire.  Each field goes out
// through a stack copy; the length bytes are strlen() truncated to a byte.
//@WRITTEN 0x00422cb4 PlayerAddEvent::pack
void PlayerAddEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   bstream->write( clientId );
   UInt8 length = strlen( name );
   bstream->write( length );
   bstream->write( length, name );
   length = strlen( squad );
   bstream->write( length );
   bstream->write( length, squad );
   bstream->write( teamMask );
   bstream->write( kills );
   bstream->write( deaths );
}

// unpack.  Also no base unpack: the addressing is not read, it is set (object 0x273, the PlayerManager).  One length
// byte is read into a single local and used for the name, then re-read for the second string; each string is NUL-terminated at
// its length (stable build: readBoundedText stores at most 63 characters and consumes the whole length; the original
// overran the 64-byte field with a length byte above 63).
#line 8129
//@WRITTEN 0x00422d8c PlayerAddEvent::unpack
void PlayerAddEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends PlayerAdd (postPlayerAddEvent, from the server's client add); one
   // from a client would put a made-up rep into the server's playerReps.  Refused as SimMessageEvent is.
   if( !verifyNotServer( manager ) )
      return;
#line 8132
   UInt8 length;
   bstream->read( &clientId );
   bstream->read( &length );
   readBoundedText( bstream, length, name, sizeof( name ) );
#line 8137
   bstream->read( &length );
   readBoundedText( bstream, length, squad, sizeof( squad ) );
#line 8140
   bstream->read( &teamMask );
   bstream->read( &kills );
   bstream->read( &deaths );
   address.objectId = PlayerManagerId;
}
IMPLEMENT_PERSISTENT_TAG( PlayerRemoveEvent, PlayerRemoveEventType );


// PlayerRemoveEvent: sizeof 0x24, base SimEvent, type 0x44e.  The wire body is the 32-bit id alone:
// neither half calls SimEvent::pack/unpack, so there are no addressing bits, and the reader addresses
// the event to the manager itself (0x273).  Registered in ssPlayerManagerEvents.cpp.

//@WRITTEN 0x00422e4c PlayerRemoveEvent::PlayerRemoveEvent
PlayerRemoveEvent::PlayerRemoveEvent()
{
   type = PlayerRemoveEventType;
   flags.set(SimEvent::Guaranteed);
   flags.set(SimEvent::Ordered);
}

//@WRITTEN 0x00422e88 PlayerRemoveEvent::post
void PlayerRemoveEvent::post(SimManager *manager, int removeId, int destManagerId)
{
   PlayerRemoveEvent *ev = new PlayerRemoveEvent();

   ev->pid = removeId;
   ev->address.objectId = PlayerManagerId;
   ev->address.managerId = destManagerId;

   manager->postCurrentEvent(ev);
}

//@WRITTEN 0x00422ec8 PlayerRemoveEvent::pack
void PlayerRemoveEvent::pack(SimManager *, Net::PacketStream *, BitStream *bs)
{
   bs->write(pid);                              // write( 4, &copy ): 32 bits, no base call
}

//@WRITTEN 0x00422eec PlayerRemoveEvent::unpack
void PlayerRemoveEvent::unpack(SimManager *manager, Net::PacketStream *, BitStream *bs)
{
   // stable build: only a server sends PlayerRemove (PlayerRemoveEvent::post, from the server's client
   // drop); one from a client would delete a live rep in the server's playerReps without
   // notifyPlayerRemoved on its vehicle.  Refused as SimMessageEvent is.
   if( !verifyNotServer( manager ) )
      return;
#line 8181
   bs->read(&pid);                             // no base call
   address.objectId = PlayerManagerId;
}


//=============================================================================================
// PlayerReadyEvent.  A server's PlayerReadyEvent is consumed by
// ssConsumeInboundEvent's own case and never reaches Persistent::create.  getClass is the macro's.
IMPLEMENT_PERSISTENT_TAG( PlayerReadyEvent, PlayerReadyEventType );

// The constructor.
//@WRITTEN 0x00422f1c PlayerReadyEvent::PlayerReadyEvent
PlayerReadyEvent::PlayerReadyEvent( Int32 managerId, Int32 id, bool rdy )
{
   type = PlayerReadyEventType;
   playerId = id;
   ready = rdy;
   refusalCode = 0;
   flags.set( Guaranteed );
   flags.set( Ordered );
   address.set( PlayerManagerId, managerId );
}

// SimEvent::pack; write(4, playerId); write(1, ready); write(4, refusalCode).
//@WRITTEN 0x00422f84 PlayerReadyEvent::pack
void PlayerReadyEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->write( playerId );
   bstream->write( ready );
   bstream->write( refusalCode );
}

// The mirror.
//@WRITTEN 0x00422ff0 PlayerReadyEvent::unpack
void PlayerReadyEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &playerId );
   // stable build: a stock client sends its own manager id here (postEventToPeerManager; the arm readies and spawns the rep it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && playerId != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 8220
   bstream->read( &ready );
   bstream->read( &refusalCode );
}


//=============================================================================================
// ScoreColumnInfoEvent, ScoreRowInfoEvent and ScoreInfoRequestEvent:
// their members are in ssScoreboardRows.cpp, PlayerManager.cpp and ssJoinEvents.cpp.
IMPLEMENT_PERSISTENT_TAG( ScoreColumnInfoEvent, ScoreColumnInfoEventType );

// Construct one column batch from the manager's actual header vector.
ScoreColumnInfoEvent::ScoreColumnInfoEvent( Int32 destId, PlayerManager *pm,
                                                  bool players, Int32 startIndex )
{
   playerColumns = players;
   start = startIndex;
   taken = 0;
   type = ScoreColumnInfoEventType;
   flags.set( SimEvent::Guaranteed );
   flags.set( SimEvent::Ordered );
   address.set( PlayerManagerId, destId );
   byteTotal = 0;
   Vector<char *> *columns = playerColumns ? &pm->playerColumnHeaders : &pm->teamColumnHeaders;
   total = columns->size();
   for( Int32 i = start; i < total; i++ )
   {
      Int32 len = strlen( (*columns)[i] ) + 1;
      if( byteTotal + len > SS_SCOREBOARD_COLUMN_PAYLOAD )
         break;
      taken++;
      strcpy( payload + byteTotal, (*columns)[i] );
      byteTotal += len;
   }
}

// Copy this batch's names out of the payload, each a new[]'d string, onto the manager's player or team header
// vector.  The first load of the matching column count is dead in the original function and kept by the compiler.
//@WRITTEN 0x0042317c ScoreColumnInfoEvent::appendStringToScoreboardColumn
void ScoreColumnInfoEvent::appendStringToScoreboardColumn( PlayerManager *pm ) const
{
   Int32 columns;
   Vector<char *> *names = playerColumns ? &pm->playerColumnHeaders : &pm->teamColumnHeaders;
   columns = playerColumns ? pm->playerColumnCount : pm->teamColumnCount;

   Int32 end = start + taken;
   Int32 offset = 0;
   for( Int32 i = start; i < end; i++ )
   {
      Int32 size = strlen( payload + offset ) + 1;
      char *copy = new char[ size ];
      strcpy( copy, payload + offset );
      names->push_back( copy );
      offset += size;
   }
}

// pack: SimEvent::pack, the kind as one flag bit, then four 32-bit fields each through a stack copy, then `byteTotal` raw
// bytes of the payload.
//@WRITTEN 0x00423250 ScoreColumnInfoEvent::pack
void ScoreColumnInfoEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->writeFlag( playerColumns );
   bstream->write( total );
   bstream->write( start );
   bstream->write( taken );
   bstream->write( byteTotal );
   bstream->write( byteTotal, payload );
}

// unpack: SimEvent::unpack, the flag (BitStream::readFlag inlined), four 32-bit reads, then `byteTotal` raw bytes into
// the payload.  stable build: byteTotal is bounded by readBoundedBytes, the payload is terminated, and taken, start and
// total are bounded against it (taken by the number of strings that end inside byteTotal), so
// appendStringToScoreboardColumn's strlen walk stays inside the payload.
#line 8292
//@WRITTEN 0x004232e8 ScoreColumnInfoEvent::unpack
void ScoreColumnInfoEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends ScoreColumnInfoEvent (sendScoreboardColumns; at a server it would resize the board the server sends from); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8295
   SimEvent::unpack( manager, ps, bstream );
   playerColumns = bstream->readFlag();
   bstream->read( &total );
   bstream->read( &start );
   bstream->read( &taken );
   bstream->read( &byteTotal );
   byteTotal = readBoundedBytes( bstream, byteTotal, payload, sizeof( payload ) );
   payload[ sizeof( payload ) - 1 ] = 0;          // valid senders end the last string there or earlier
   if( byteTotal < (Int32) sizeof( payload ) )
      payload[ byteTotal ] = 0;
   Int32 strings = 0;
   for( Int32 i = 0; i < byteTotal; i++ )
      if( !payload[ i ] )
         strings++;
   if( taken < 0 || taken > strings )
      taken = strings;
   if( start < 0 )
      start = 0;
   // review note (a): the stock senders (updateScoreboardColumns) stop at 0x31 columns, so a total over that
   // is not a valid sender's; it would size every rep's cell array (new char*[total]) from the wire.
   if( total < 0 )
      total = 0;
   if( total > 0x31 )
      total = 0x31;
#line 8302
}

IMPLEMENT_PERSISTENT_TAG( ScoreRowInfoEvent, ScoreRowInfoEventType );

// Registered in ssPlayerManagerEvents.cpp, with the other events of the original PlayerManager TU.

// The constructor used by the server when posting a row.
ScoreRowInfoEvent::ScoreRowInfoEvent( Int32 destId, bool playerRow, Int32 id,
                                          const ScoreRowInfo *cells )
{
   isPlayerRow = playerRow;
   rowId = id;
   payloadLen = 0;
   type = ScoreRowInfoEventType;
   flags.set( SimEvent::Guaranteed );
   flags.set( SimEvent::Ordered );
   address.set( PlayerManagerId, destId );
   for( Int32 i = 0; i < cells->count; i++ )
   {
      Int32 len = cells->strings[i] ? strlen( cells->strings[i] ) : 0;
      if( payloadLen + len + 1 > SS_SCOREROW_PAYLOAD_MAX )
         break;
      if( len )
         strcpy( payload + payloadLen, cells->strings[i] );
      else
         payload[payloadLen] = 0;
      payloadLen += len + 1;
   }
}

// Replace the strings of the array with the packed names: for each slot below the array's count and while payload
// bytes remain, the old string is delete[]'d and the slot nulled, and a non-empty name is copied into a new[]'d string.
//@WRITTEN 0x004234a0 ScoreRowInfoEvent::copyNamesIntoPointerArray
void ScoreRowInfoEvent::copyNamesIntoPointerArray( ScoreRowInfo *names ) const
{
   Int32 offset = 0;
   for( Int32 i = 0; i < names->count; i++ )
   {
      if( offset >= payloadLen )
         break;
      Int32 length = strlen( payload + offset );
      delete [] names->strings[ i ];
      names->strings[ i ] = 0;
      if( length )
      {
         names->strings[ i ] = new char[ length + 1 ];
         strcpy( names->strings[ i ], payload + offset );
      }
      offset += length + 1;
   }
}

//@WRITTEN 0x0042353c ScoreRowInfoEvent::pack
void ScoreRowInfoEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *stream )
{
   SimEvent::pack( manager, ps, stream );
   stream->writeFlag( isPlayerRow );
   stream->write( rowId );
   stream->write( payloadLen );
   stream->write( payloadLen, payload );
}

//@WRITTEN 0x004235a8 ScoreRowInfoEvent::unpack
void ScoreRowInfoEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *stream )
{
   // stable build: only a server sends ScoreRowInfoEvent (sendUpdatedScoreboardRows); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8367
   SimEvent::unpack( manager, ps, stream );
   isPlayerRow = stream->readFlag();
   stream->read( &rowId );
   stream->read( &payloadLen );
   payloadLen = readBoundedBytes( stream, payloadLen, payload, sizeof( payload ) );
   payload[ sizeof( payload ) - 1 ] = 0;          // copyNamesIntoPointerArray's strlen walk ends inside the payload
   if( payloadLen < (Int32) sizeof( payload ) )
      payload[ payloadLen ] = 0;
#line 8372
}
IMPLEMENT_PERSISTENT_TAG( ScoreInfoRequestEvent, ScoreInfoRequestEventType );

void ScoreInfoRequestEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   // Each field goes out through a stack copy, as the original pack does.  The 32-bit write reads one
   // byte past its source (BitStream::writeBits' loop), so handing it the event's own requestKind reads
   // past the heap block whenever the event ends an arena: an unmapped page, c0000005.
   Int32 clientIdCopy = clientId;
   bstream->write( 4, &clientIdCopy );
   Int32 requestKindCopy = requestKind;
   bstream->write( 4, &requestKindCopy );
}

//@WRITTEN 0x0042369c ScoreInfoRequestEvent::unpack
void ScoreInfoRequestEvent::unpack( SimManager *manager, Net::PacketStream *ps,
                                      BitStream *bstream )
{
   // The exact mirror of pack, in the same order.
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &clientId );
   // stable build: a stock client sends its own manager id here (requestScoreInfo; the arm sends the board to the id it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && clientId != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 8394
   Int32 mode;
   bstream->read( &mode );
   requestKind = mode;
}


// postSmallStatusEvent -- a HostilitiesChangedEvent addressed to the player
// and posted with postCurrentEvent.  The HostilitiesChanged arm sends one per player.
//@WRITTEN 0x004236f0 postSmallStatusEvent
static void postSmallStatusEvent( SimManager *manager, Int32 clientId )
{
   HostilitiesChangedEvent *ev = new HostilitiesChangedEvent;
   ev->address.set( PlayerManagerId, clientId );
   manager->postCurrentEvent( ev );
}


//=============================================================================================
// HostilitiesChangedEvent.

IMPLEMENT_PERSISTENT_TAG( HostilitiesChangedEvent, HostilitiesChangedEventType );

// packTeamMaskTable( bstream ) and nothing else -- no SimEvent::pack.
//@WRITTEN 0x00423778 HostilitiesChangedEvent::pack
void HostilitiesChangedEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   packTeamHostility( bstream );
}

// unpackTeamMaskTable( bstream ); then the address is SET to 627, not read.
//@WRITTEN 0x00423788 HostilitiesChangedEvent::unpack
void HostilitiesChangedEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only a server sends HostilitiesChangedEvent (one per rep; its unpack writes the team hostility table); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8427
   unpackTeamHostility( bstream );
   address.set( PlayerManagerId );
}


//=============================================================================================
// HudMapViewOffsetEvent.

IMPLEMENT_PERSISTENT_TAG( HudMapViewOffsetEvent, HudMapViewOffsetEventType );

// write(4, offsetX); write(4, offsetY) -- no SimEvent::pack.
//@WRITTEN 0x004237b8 HudMapViewOffsetEvent::pack
void HudMapViewOffsetEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->write( offset.x );
   bstream->write( offset.y );
}

// read(4, &offsetX); read(4, &offsetY); the address is SET to 627.
//@WRITTEN 0x004237fc HudMapViewOffsetEvent::unpack
void HudMapViewOffsetEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only a server sends HudMapViewOffsetEvent (to each rep; the arm saves and flushes the map view); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8449
   bstream->read( &offset.x );
   bstream->read( &offset.y );
   address.set( PlayerManagerId );
}


//=============================================================================================
// GameInfoEvent.
IMPLEMENT_PERSISTENT_TAG( GameInfoEvent, GameInfoEventType );

// SimEvent::pack; len = strlen(info) + 1 (the terminator travels), as an Int32;
// write(len); write(len, info).
//@WRITTEN 0x0042384c GameInfoEvent::pack
void GameInfoEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   Int32 len = strlen( info ) + 1;
   bstream->write( len );
   bstream->write( len, info );
}

// SimEvent::unpack; read(4, &len); read(len, info); the address is SET to 627.
//@WRITTEN 0x004238a8 GameInfoEvent::unpack
void GameInfoEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends GameInfoEvent (to each rep; at a server it would replace the text sent to every joining client); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8474
   SimEvent::unpack( manager, ps, bstream );
   Int32 len;
   bstream->read( &len );
   len = readBoundedBytes( bstream, len, info, sizeof( info ) );   // valid texts carry their terminator on the wire
   if( !len )
      info[ 0 ] = 0;
   info[ sizeof( info ) - 1 ] = 0;
#line 8478
   address.set( PlayerManagerId );
}


//=============================================================================================
// PlayerManager::processEvent's camera arms (types 0x447 and 0x445).  The set is the manager's
// object 0x24 = GhostManagerSetId, read by index with no null test; each member's packet-stream field is its
// owning PacketStream and that stream's id goes into both address fields.  The copy is the implicit
// assignment, then flags |= 9 = Guaranteed|Ordered, then postCurrentEvent.  Answers true.
//=============================================================================================
//@WRITTEN 0x00423904 PlayerManager::broadcastCameraEasyEvent
bool PlayerManager::broadcastCameraEasyEvent( const SimCameraEasyEvent *event )
{
   SimSet *set = (SimSet *) getManager()->findObject( GhostManagerSetId );
   for( int i = 0; i < set->size(); i++ )
   {
      Net::GhostManager *gm = (Net::GhostManager *) ( *set )[ i ];
      SimCameraEasyEvent *ev = new SimCameraEasyEvent;
      *ev = *event;
      ev->flags.set( SimEvent::Guaranteed | SimEvent::Ordered );
      SimObjectId streamId = gm->getOwner()->getId();
      ev->address.set( streamId, streamId );
      getManager()->postCurrentEvent( ev );
   }
   return true;
}

//@WRITTEN 0x00423a0c PlayerManager::broadcastCameraOrbitEvent
bool PlayerManager::broadcastCameraOrbitEvent( const SimCameraOrbitEvent *event )
{
   SimSet *set = (SimSet *) getManager()->findObject( GhostManagerSetId );
   for( int i = 0; i < set->size(); i++ )
   {
      Net::GhostManager *gm = (Net::GhostManager *) ( *set )[ i ];
      SimCameraOrbitEvent *ev = new SimCameraOrbitEvent;
      *ev = *event;
      ev->flags.set( SimEvent::Guaranteed | SimEvent::Ordered );
      SimObjectId streamId = gm->getOwner()->getId();
      ev->address.set( streamId, streamId );
      getManager()->postCurrentEvent( ev );
   }
   return true;
}

//=============================================================================================
// CDAudioCommandEvent.
IMPLEMENT_PERSISTENT_TAG( CDAudioCommandEvent, CDAudioCommandEventType );

// SimEvent::pack; write(command); write(count); for each of count: write(tracks[i]).
// The bound is re-read from the count every iteration.
//@WRITTEN 0x00423af0 CDAudioCommandEvent::pack
void CDAudioCommandEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   bstream->write( command );
   bstream->write( count );
   for( Int32 i = 0; i < count; i++ )
      bstream->write( tracks[ i ] );
}

// The mirror, then the address is SET to 627.
//@WRITTEN 0x00423b70 CDAudioCommandEvent::unpack
void CDAudioCommandEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends CDAudioCommandEvent (the cycle to a joining or every rep; the console commands process theirs locally. At a server the arm would reset the cycle and send it to every player); a server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 8542
   SimEvent::unpack( manager, ps, bstream );
   bstream->read( &command );
   bstream->read( &count );
   // stable build: tracks holds 64 (a stock sender's count comes from a list of at most 64); a count outside
   // 0..64 is dropped like readBoundedBytes drops a length: the entries are skipped and the list is empty.
   if( count < 0 || count > 64 )
   {
      bstream->skipBytes( count >= 0 && count <= 0x1fffffff ? count * 4 : -1 );
      count = 0;
   }
#line 8545
   for( Int32 i = 0; i < count; i++ )
      bstream->read( &tracks[ i ] );
   address.set( PlayerManagerId );
}


//=============================================================================================
// PreLoadEvent.
IMPLEMENT_PERSISTENT_TAG( PreLoadEvent, PreLoadEventType );

// SimEvent::pack; len = strlen(name) as an Int32; write(len); if( len )
// write(len, name); write(managerId).
//@WRITTEN 0x00423c00 PreLoadEvent::pack
void PreLoadEvent::pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::pack( manager, ps, bstream );
   Int32 len = strlen( name );
   bstream->write( len );
   if( len )
      bstream->write( len, name );
   bstream->write( managerId );
}

// SimEvent::unpack; name[0] = 0; read(4, &len); if( len ) read(len, name);
// name[len] = 0; read(4, &managerId); the address is SET to 627.
//@WRITTEN 0x00423c7c PreLoadEvent::unpack
void PreLoadEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   SimEvent::unpack( manager, ps, bstream );
   name[ 0 ] = 0;
   Int32 len;
   bstream->read( &len );
   len = readBoundedBytes( bstream, len, name, sizeof( name ) - 1 );
#line 8579
   name[ len ] = 0;
   bstream->read( &managerId );
   // stable build: a stock client sends its own manager id here (postPreloadRequest; the arm sends the list to the id it names); a server takes no other,
   // since the connection already names the sender.  A mismatch at a server is an invalid packet.
   if( ps && managerId != (Int32) ps->getId() && !verifyNotServer( manager ) )
      return;
#line 8581
   address.set( PlayerManagerId );
}

// ~PlayerSelectVehicleEvent, ~MissionEndNotifyEvent and
// PlayerManager::processQuery (which answers false to every query and never calls the parent)
// are inline in their class bodies.
