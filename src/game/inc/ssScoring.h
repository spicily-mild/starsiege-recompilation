#ifndef _SSSCORING_H_
#define _SSSCORING_H_

//
// Scoring, transcribed from postMissionStatusMessage, which notifyPlayerRemoved
// calls when a vehicle is removed. ClientRep counters:
//
//     kills      getKills  id 41, handler
//     deaths     getDeaths id 42, handler
//     spawns used this mission
//
// The spawns-used count is incremented on the victim's rep when they die, zeroed for every client by
// endMission while kills and deaths are not, and compared against the spawn limit (the host
// screen's IDSIC_SPAWN_LIMIT): the per-mission count the spawn limit bounds.
//

// The team-mask index is bitMaskToIndex, bitMaskToIndex in ssTeamBalance.h; it is the
// same subtracting chain as SSHercObject::teamMaskToColorIndex: masks 0, 1, 3, 7 ->
// 0, 1, 2, 3, and -1 for anything else.

// This tree's team is an index; the original rule wants a bitmask. Not a original
// routine: an adaptation, so that an index is not passed to bitMaskToIndex. The tree's "no team" is
// -1, which reaches a UInt8 as 255; mapping it to mask 0 is right, since ssScoreKill's zero
// short-circuit is the original "an unaffiliated participant is always a valid target".
inline UInt8 teamMaskFromTreeIndex( Int32 treeTeamIndex )
{
   return ( treeTeamIndex >= 0 && treeTeamIndex < 4 )
             ? (UInt8) ( 1 << treeTeamIndex )
             : (UInt8) 0;
}

//---------------------------------------------------------------------------------------------
// The 0x401 event is SimMessageEvent (1025): SimEvent::pack followed by the
// mostSignificantIntBit-width encoding of one integer.
//
// endMission, PlayerManager's match end: missionEndConditionMet (handler)
// and notifyMissionEnd (off-server it refuses, and it requires argc == 2) each resolve
// object 0x273 through manager->vtbl[0x68], cast it and call this.
//
//     this->[0x4c]++                              ; requests, counted whether or not they take
//     if( this->[0x50] )  return                  ; already ended
//     this->[0x50] = 1
//
//     executef( <console>, 1, "onMissionEnd" )    ; the script hook (.data 0x6cbb62)
//
//     for( i = 0; i < this->[0x468]; ++i )        ; count, array
//     {
//         client = this->[0x474][i]
//         client->[0xb0] = 0
//         notifyScoreThresholdObservers( this, client )
//         ev = operator_new( 0x24 )               ; type 0x401, flags |1 |8, [0x20]=4,
//         ...                                     ; [0x14] = the PlayerManager id
//         manager->vtbl[0x54]( ev )               ; posted through this->[0x44]
//         if( client->[0xbc] )  client->[0xbc]->[0x430] = 1     ; a byte on the player's vehicle
//     }
//
// endRequests is a generation counter and ended the one-shot latch; merging them would make a second
// missionEndConditionMet re-run the body. client->[0xbc] is the player's vehicle, the same
// the rep's vehicle member the spawn path writes. Not modelled: notifyScoreThresholdObservers, the event's
// remaining fields and the call after the loop. The reps are supplied by the caller,
// and a client with no vehicle is skipped.
//---------------------------------------------------------------------------------------------
// The match end conditions that drive endMission:
//
//     HandleUpdateTickEvent     a scheduled end, epoch-guarded
//     PostMissionStatusMessage  the frag limit
//     PostMissionStatusMessage  the spawn limit / last man standing
//     The console command
//
// Globals, named from the original string table:
//
//     ds:0x6cacc8  Int32  IDSIC_SPAWN_LIMIT        ds:0x6cacd4  Int32  IDSIC_MAX_TECH_LEVEL
//     ds:0x6caccc  Int32  IDSIC_FRAG_LIMIT         ds:0x6cace8  UInt8  IDSIC_GAME_TYPE
//                                                  ds:0x6cace9  UInt8  IDSIC_ALLOW_DROP
//
//     IDSTR_FRAG_LIMIT_REACHED   "Frag limit reached by %s with %d kills.  Mission completed."
//     IDSTR_SPAWN_LIMIT_REACHED  "Spawn limit reached.  Mission completed."
//
// (the frag message is sprintf'd with a name and a count; the spawn message is posted directly).
// Both limits are read by writeServerInfoResponse and buildConnectPacket
// and advertised to clients. Both rules live inside postMissionStatusMessage: scoring a kill is
// what asks whether the match is over.
//
// The frag limit:
//
//     limit = ds:0x6caccc                            ; IDSIC_FRAG_LIMIT
//     if( limit == 0 )                 -> no limit, nothing happens
//     if( !killerRep )                 -> nothing
//     if( limit > killerRep->kills )  -> not reached
//     else { announce by chat; endMission() }
//
// Reaching the limit exactly ends the match. The spawn limit, is last man standing:
//
//     out = 0
//     for( i = 0; i < this->[0x468]; ++i )
//         if( clients[i]->spawnsUsed >= spawnLimit )  out++
//
//     if( count == 1 )  end = ( out >= 1 )
//     else if( count > 1 )  end = ( out >= count - 1 )
//
// A player is out once their per-mission death count reaches the spawn limit; the match ends when
// everyone but one is out. The one-player case is a separate branch: `out >= count - 1` would be
// `out >= 0` and end a solo match at once, while the original code tests `out != 0`.
//
// The fourth caller is an epoch guard:
//
//     seq = (Int32)( payload & 0xffff0000 ) >> 16
//     if( seq != this->[0x4c] )  return
//     endMission()
//
// A scheduled end carries a sequence number in the high half of its payload and fires only if it
// still matches the request counter, which is why that member is a counter: it invalidates stale
// scheduled ends. Only the guard is modelled.

//---------------------------------------------------------------------------------------------
// The explosion policy -- postBlastIfDamageThresholdMet:
//
//     if( damageLevel < threshold )  return     ; the threshold is 1.0f; below it, post nothing
//
// The field is a normalised damage fraction (0.0 intact, 1.0 destroyed); the test is strictly below, so
// exactly 1.0 explodes. Nothing in the image stores a float to that field (seven store forms scanned),
// so the policy is transcribed and its input is not.


#endif
