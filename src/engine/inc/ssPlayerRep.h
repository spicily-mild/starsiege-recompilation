#ifndef _SSPLAYERREP_H_
#define _SSPLAYERREP_H_

//
// PlayerRep -- the original per-player record of Starsiege.exe's PlayerManager, at its original layout.
//
// R2 declared it; R3 puts it to use: PlayerManager::playerReps (Vector<PlayerRep *>)
// holds one per client in add order, and each ClientRep points at its own (ClientRep::rep). The
// per-player scoreboard state moved here from ClientRep -- kills, deaths, the score cells and their
// last-sent version -- so there is one storage for each. The tree's ClientRep
// (fear/inc/PlayerManager.h) keeps the Tribes net plumbing.
//
// There is no rtti descriptor for it (find_rtti: NO descriptor) and no out-of-line constructor: the
// original image allocates it with `push 0xe4 ; call operator_new` in onPlayerAdd and in
// the client's 0x44d arm of processEvent, and initialises every field inline right
// after (the same stores). So the size and the
// offsets below come from those stores and from the readers named against each field -- all
// disassembly, read from the function starts. One source (code), not two. The type name is the
// original build's own: the class record of PlayerManager types its playerReps member with
// descriptor, 'Vector<PlayerRep *>'.
//
//   onPlayerAdd, the inline initialiser, in its own order:
//     ScoreRowInfo's constructor inlined (three dwords cleared),
//     then the rest of the record cleared field by field in the original order (bytes and dwords),
//     with one byte set to 1 and one dword set to -1.
//
// And the top closes: the last field is the 4-byte pointer, and 0xe0 + 4 == 0xe4 == the
// allocation.
//
// THE 12-BYTE score-CELL record is PlayerManager::StringArray (its clear() is freeArrayOfArrays
// and its resizeTo() reallocPointerArray, both paired identical), so this
// header includes PlayerManager.h for it.  The original type descriptor names it ScoreRowInfo
// ('ScoreRowInfo[4]' on the manager); the alias below records that name.
//

#include <PlayerManager.h>


//
// The record.  Each field's reader is the evidence for its role; "not read" means exactly that.
class Vehicle;

struct PlayerRep
{
   Int32          id;             // the client manager's id: onPlayerAdd stores its connection
                                  //        id here; findEntryById matches it
   char           name[ 64 ];     // makeDefaultPlayerName( pm, req, rep+4 ); printPlayerList "%-25s"
   char           connection[ 32 ];  // memcpy'd from the connection string, NUL-terminated
                                  // getConnection's arm reads it
   char           squad[ 64 ];    // strncpy 0x3f, NUL; getSquad reads it
   UInt8          team;           // chooseTeamForNewPlayer's result, a team MASK
                                  //        printPlayerList hands it to maskToTagString
   // kills and deaths are named by measurement.  The console command getKills (id 41)
   // ends `sprintf(buf, "%d", entry->[0xa8])` and getDeaths (id 42) ends
   // `sprintf(buf, "%d", entry->[0xac])`; clearAllPlayerScoreFields zeroes both.
   Int32          kills;
   Int32          deaths;
   Int32          spawnsUsed;     // zeroed by onPlayerAdd and the round reset; ++ on the death; compared with the spawn limit
   // ping: printPlayerList column 6 under the header "Id Name Team Kills Deaths Ping"
   // getPing prints it. The only stores in the image are the zeroes of the two
   // initialisers: the original value is always 0.
   Int32          ping;
   UInt8          autoDrop;       // 1 in the initialiser, then onPlayerAdd's autoDrop argument
                                  // when set, the vehicle-create request is processed at once
   Vehicle *vehicle;     // the controlled vehicle: clearPlayerBackReference
                                  //        (onDeleteNotify) clears it; the manager's dtor
                                  //        deleteObject()s it
   Int32          selectedVehicleDefinitionId; // handlePlayerVehicleSelect stores Vehicle::definitionId;
                                             //        say/say3D also match this value to a player id
   PlayerPacketStreamClient     *psc;            // findObject(id)->findObject("PlayerPacketStreamClient")
   bool           ready;         // the player's ready flag: set by the server's PlayerReadyEvent answer, cleared by startMission, locks the wait-room controls
   ScoreRowInfo   scoreCells;     // per-player score cells, resized to the player-column count
                                  // its version is the row's version
   Int32          scoreCellSeq;   // -1 in the initialiser: the version this client was LAST
                                  //        SENT (sendUpdatedScoreboardRows)
   Int32          vehicleBlobSize;        // length in bytes of vehicleBlob (loadPersistentFromMemory's size); zeroed twice by onPlayerAdd
   char          *vehicleBlob;        // the player's serialised vehicle (select-vehicle event payload); owned: onPlayerRemove and the manager's dtor delete[] it

   // The inline initialiser, as a constructor: `new PlayerRep` is what both original sites are
   // (operator_new(0xe4), a null test, the stores, the pointer).  The member scoreCells is built
   // first, then the body's stores in the original order.
   PlayerRep()
   {
      id          = 0;
      name[0]     = 0;
      connection[0] = 0;
      squad[0]    = 0;
      team        = 0;
      kills       = 0;
      deaths      = 0;
      spawnsUsed  = 0;
      ping        = 0;
      ready      = 0;
      autoDrop    = 1;
      vehicle     = 0;
      selectedVehicleDefinitionId     = 0;
      psc         = 0;
      vehicleBlobSize     = 0;
      vehicleBlob     = 0;
      scoreCellSeq = -1;
   }

   // The destructor the original delete sites expand inline (onPlayerRemove, the manager's destructor
   // destroyObjectArrayOfArrays): the vehicle blob is delete[]'d, then the member
   // ScoreRowInfo frees its cells through freeArrayOfArrays, then the record itself is freed.
   ~PlayerRep() { delete [] vehicleBlob; }
};


#endif
