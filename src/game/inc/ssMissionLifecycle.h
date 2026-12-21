#ifndef _SSMISSIONLIFECYCLE_H_
#define _SSMISSIONLIFECYCLE_H_

//
// ssMissionLifecycle.h -- the mission clock, the mission-start hook, and the two scoreboard
// routines that hang off notifyScoreThresholdObservers, all methods on the original PlayerManager (object id 627 = 0x273):
//
//    scheduleNextRoundTimer
//    invokeOnMissionStart
//    updateScoreBoard
//    constructScoreThresholdEvent
//
// PlayerManager members used here:
//     the SimManager (its clock is a float)
//     the mission epoch, see SSMissionClock below
//     the end-of-mission one-shot latch (ssScoring.h)
//     the mission-start one-shot latch; invokeOnMissionStart sets it
//     client count
//     client record array (of pointers)
//     TEAM column count
//     player column count
//     the scoreboard version counter
//     four 12-byte team scoreboard rows: {count, char**cells, version}
//
// A client record has:
//     the client id; also the SimAddress managerId used to reach them
//     a selector for which event invokeOnMissionStart sends; what it means is not recovered
//     the player's vehicle
//     the per-client ready flag, read by the caller
//     scoreboard cell count
//     scoreboard cells, char*[count]
//     this row's scoreboard version
//     the version this client was last sent
//
// SimEvent's original layout is this tree's (the shared constructor clears the flags and the address, and sets the
// object id to -1); SimMessageEvent (0x401) adds its message word after SimEvent's 0x20 bytes, for 0x24 bytes total.
//

#include <FearDcl.h>
#include <ssEventTypes.h>
#include <base.h>


//---------------------------------------------------------------------------------------------
// The mission clock -- scheduleNextRoundTimer.
//---------------------------------------------------------------------------------------------
//
// The PlayerManager's mission epoch. Every timer this arms carries (epoch << 16) | tag in the
// SimMessageEvent's message word, and handleUpdateTickEvent re-checks it before acting
// (the high word of the argument is taken as a signed 16-bit value compared with the epoch), so a timer armed before
// the epoch moved is discarded. The same member is endMission's "endRequests" (ssMatchEnd, ssScoring.h): both endMission and this
// bump it, and every bump invalidates the timers in flight.
// The low 16 bits of a SimMessageEvent message from PlayerManager select the action through a jump table indexed by the
// low word; values above 7 are dropped.
enum
{
   SSMissionMsg_Start        = 0,   // -> startMission.  No epoch check.
   SSMissionMsg_Warn60       = 1,
   SSMissionMsg_Warn30       = 2,
   SSMissionMsg_End          = 3,   // -> endMission.  Epoch-checked.
   SSMissionMsg_ToShell      = 4    // -> returnToShellScreen.  No epoch check.
                                    //    The message endMission itself posts ([0x20]=4).
};


//---------------------------------------------------------------------------------------------
// The mission-start hook -- invokeOnMissionStart.
//---------------------------------------------------------------------------------------------
//
// The script hook is "onMissionStart", called as
//
//     _itoa( id, buf, 10 );
//     Console->executef( 2, "onMissionStart", buf );
//
// so the hook takes one argument, the client id as a decimal string; argc is the literal 2. It is
// global-once: the guard is the PlayerManager's mission-start latch, and the caller loops over every client calling this
// once each. The original body is invokeOnMissionStart( PlayerManager *, Int32 ) in PlayerManager.cpp.

// Nothing here reads it; what it gates is not recovered. It is defined so the write is reproduced.
extern UInt8 ssMissionStartFlag;

//---------------------------------------------------------------------------------------------
// The scoreboard cell cache -- updateScoreBoard.
//---------------------------------------------------------------------------------------------
//
// It evaluates one console function per scoreboard column per row and caches the string each
// returned, so that notifyScoreThresholdObservers sends only the rows whose text changed. It opens
// with a float memo of the manager's clock:
//
//     compare the manager's clock with the memo; equal -> return
//     store the clock in the memo
//
// The per-cell dirty check has four arms:
//
//     cached == NULL && fresh == NULL   -> nothing, not even a version bump
//     fresh  == NULL                    -> delete[] cached, store NULL, BUMP the version
//     cached == NULL                    -> copy fresh in, BUMP          (no stricmp)
//     otherwise                         -> stricmp; equal -> nothing at all
//                                                    else -> delete[], copy, BUMP
//
// The version written is the PlayerManager's version counter + 1: the row is stamped one ahead of the counter,
// which catches up in the tail below.
// The two console variable names and the call template, read from .data (no leading `$`):
//
//     "ScoreBoard::PlayerColumnFunction%d"
//     "%s(%d);"
//     "ScoreBoard::TeamColumnFunction%d"
//     "%s(%d);"                      (a second copy)
//
// Columns are numbered from one (the zero-based loop counter plus 1). The column function
// is called with one argument: for a player row the client id, for a team row the value out of
// the four dwords { 1, 2, 4, 8 } -- a team bitmask, not the index 0..3.
extern const Int32 SS_SCOREBOARD_TEAM_ARGS[ 4 ];



//---------------------------------------------------------------------------------------------
// The scoreboard row event -- constructScoreThresholdEvent.
//---------------------------------------------------------------------------------------------
//
// A constructor, not a factory: `this` arrives in a register, it returns it and ends `ret 8` (two stack
// arguments on top of the register triple). The caller operator_new's 0x34c bytes
// and passes the block in.
//
// The event is type 0x460, flags Guaranteed|Ordered, addressed
// { objectId 627, managerId = the destination client }. Its own fields:
//
//     byte   1 for a player row, 0 for a TEAM row   (the last register argument)
//     int    the row id: the client id, or the team index 0..3
//     int    bytes written into the tail
//     char[0x320]   the cells, each NUL-terminated, packed end to end
//
// Per cell:
//
//     len = cell ? strlen(cell) : 0
//     if ( written + len + 1 > 0x320 )  STOP -- break out of the loop entirely
//     if ( len )  copy len+1 bytes (Borland's inline strcpy: a scan for the NUL,
//                 then a dword copy of the count >> 2 and a byte copy of the remainder, the count being len+1)
//     else        write a single 0 byte
//     written += len + 1
//
// The NUL is counted and copied, exactly 800 bytes is allowed, a NULL cell still costs one byte, and
// truncation is a silent stop.
enum { SS_SCOREROW_PAYLOAD_MAX = 0x320 };      // 800

// The live body is the ScoreRowInfoEvent constructor in PlayerManager.cpp.


//---------------------------------------------------------------------------------------------
//---------------------------------------------------------------------------------------------
//
// The full message decode. The payload is (epoch<<16)|subtype and the mask matters: the
// epoch occupies the high half on every timer-armed message, so an unmasked `switch` matches nothing
// after the first mission. The seven enumerators above are the jump table; more live behind an
// escape, up to 0x468:
//
//     mask the payload with 0xffff
//     above 7: handled in the escape arms below
//     7: the unfreeze, reached without the table
//     0..6: the seven-entry jump table (unsigned compare)
//
//     escape arms: 8, 9, 12, 13, 14 and 0x468 are live; 10 and 11 are the holes
//
// Fourteen live arms and two holes below 14.
enum
{
   SSMissionMsg_ServerShutdown = 5,    // -> the 30-second shutdown: kicks every player
   SSMissionMsg_Quit         = 6,
   SSMissionMsg_Unfreeze     = 7,
                                       //    the inverse of returnToShellScreen's freeze
   SSMissionMsg_Priority     = 8,
   SSMissionMsg_Teardown     = 9,
   SSMissionMsg_Debrief      = 12,
   SSMissionMsg_Canvas       = 13,
   SSMissionMsg_PlayDemo     = 14,
   SSMissionMsg_SmallStatus  = 0x468
};




#endif
