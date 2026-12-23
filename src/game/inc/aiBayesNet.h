#ifndef _SSAILEAVES_H_
#define _SSAILEAVES_H_

class WeaponArray;
class SimObject;

#include <types.h>
#include <ssGroundLightLevel.h>
// forward declarations (TF2b)
class Vehicle;

//
// ssAiLeaves -- seven leaf functions, 3,203 real bytes, transcribed from Starsiege.exe.
//
//     EvaluateAiSubNetwork          837 real bytes
//     The fourth selectionContains
//                                               710 real bytes
//     "findClosestSubsystemInArc"
//     SampleGroundLightLevel         622 real bytes
//     The sensor-contact comparator 261 real bytes   -- no symbol, no row; see below
//     SetTimeSlice                   79 real bytes   (json span  84)
//     UpdateMovement                 67 real bytes   (json span  68)
//
// None of the seven was already transcribed.
//
// Four declarations, two call sites (ssLocoState.cpp:127, ssLocoTerrain.cpp:495), NO definition.
// This file supplies the bodies under those exact existing spellings; no fifth and sixth name is
// introduced.
//
// This header's older declaration-only status is superseded by the typed sampler in
// ssGroundLightLevel.h. The other entry points below keep their existing ownership and wiring.
//
//---------------------------------------------------------------------------------------------
// Why it has no row, and where its extent comes from
//---------------------------------------------------------------------------------------------
//
// The 510-byte remainder of that span holds at least four separate things, and the comparator is
// the last of them:
//
//     Unnamed code
//     A 7-byte stub: it loads a double constant and returns
//     Its 8-byte pool: 0x465f8def8808b024 == 1.0e31 exactly.  THIS IS
//                              THE sentinel inc/ssSubsysSensor.h:379 records readTimerIfRunning
//                              returning for a stopped timer -- found from a second, unrelated
//                              direction, and it is a double (`dd 05`), not a single.
//     THE comparator, 261 bytes
//     initSubsystemStateBlock_54fd8c
//
// The extent is from the disassembly, not from a span: the first `ret` that no earlier branch
// jumps past is the last one, and all eighteen branch targets inside the body land at or before
// the one before it.  261 bytes.
//
// Nothing else in the image names the address, so it is not in a vtable and has no second
// consumer.
//
// The prior `ssGetMaterial(void**)` declaration and byte-base transcription are superseded
// by `ssGroundLightLevel.h`. The original output is a float; a Vehicle member stores that sampled level.
//
//---------------------------------------------------------------------------------------------
// Two more names that are worse than nothing, both handled by keeping the existing VA-spelling.
//---------------------------------------------------------------------------------------------
//
//   There is no arc, no angle, no cone and no
//               search in its 627 bytes.  It walks the damage entry vector once, repairs the entry
//               with the most missing hit points at one rate, and transfers hit points from the
//               fullest entry to it at another -- capped at half the difference so it cannot
//               overshoot.  A name that fits: repairAndRedistributeArmor.  The Vehicle's armor member is the armor
//               subsystem sub-object, and the existing
//               spelling inc/ssSubsysSensor.h:367 already uses is kept so nothing has to move.
//
//   It is a 40-unit box query for a hostile
//               and a one-shot callout.  It calls one of the other three (Vehicle::idIsInSelection,
//               as one of five reject tests, which is presumably how the name spread.
//               A name that fits: announceNearbyHostileOnce.
//

//---------------------------------------------------------------------------------------------
// THE constants, every one out of a compare, a store or a pool load.
//---------------------------------------------------------------------------------------------
enum SSAiLeavesCodes
{
   SS_AI_CONTAINER_OBJECT_ID   = 7,
   SS_AI_BOX_QUERY_MASK     = 0x21400100L,  // the box query's word
   SS_AI_TYPE_VEHICLE_TEAM    = 0x00000200L,
   SS_AI_TYPE_STATIC_TEAM    = 0x00800000L,
   // original event vtables (first) then the second set
   SS_AI_SCRIPT_ARGC           = 3,
   SS_AI_ITOA_RADIX            = 10,
   SS_AI_CHAT_BASE_INDEX       = 0x16,
   SS_AI_CHAT_WEIGHT           = 4
};

enum SSAiContactFlags
{
   SS_AI_CONTACT_FLAG_TEAMED   = 0x04
};

enum SSAiAimMode
{
   // Vehicle::aimSolveMode: which body part the aim solution targets.  The five values are the
   // indices of the pilot-skill net's five outputs (targetLeftBodyOutput .. targetRandomOutput, the Bayes
   // node names bound by loadPilotSkillBayesNet), and the winner of the evaluation is stored.
   SS_AI_AIM_LEFT_BODY         = 0,
   SS_AI_AIM_RIGHT_BODY        = 1,
   SS_AI_AIM_BODY              = 2,            // the default, (targetBodyOutput is the incumbent)
   SS_AI_AIM_WEAPON            = 3,
   SS_AI_AIM_RANDOM            = 4
};

// The pools, spelled with the address they were read from and the width of the reading
// Instruction.
#define SS_AI_ONE               1.0f
#define SS_AI_ZERO              0.0f
#define SS_AI_MINUS_ONE       (-1.0f)
#define SS_AI_EPSILON           0.001f
#define SS_AI_HALF              0.5f
#define SS_AI_PROBE_DEPTH       100.0f
#define SS_AI_LUM_R             0.299f
#define SS_AI_LUM_G             0.587f
#define SS_AI_LUM_B             0.114f
#define SS_AI_LUM_GAIN          2.0f
#define SS_AI_BOX_HALF_EXTENT   40.0f      // Immediate 0x42200000, /c6/ce -- not a pool
#define SS_AI_CHAT_PROBABILITY  0.6f
                                           //   IsZero(), EQUAL_F 1e-6, squared -- the SAME
                                           //   constant inc/ssSensorNet.h met
// The three x87 LONG double (tbyte) entries, read with
// a TBYTE load (db 2d) -- a third float width in one pool, and the reason the pool cannot be split
// by looking at the bytes.  16/15 scaled by 2^-12, 2^-8 and 2^-4, which are 1/0xf00, 1/0xf0, 1/0xf:
// they normalise the three nibbles of a 4-4-4 packed colour word to 0..1.
#define SS_AI_NIBBLE_HI_SCALE  (1.0L / 3840.0L)
#define SS_AI_NIBBLE_MID_SCALE (1.0L /  240.0L)
#define SS_AI_NIBBLE_LO_SCALE  (1.0L /   15.0L)


//=============================================================================================
// THE seven.  Six use a spelling that already exists in the tree; the seventh has none.
//=============================================================================================

// inc/ssSubsysSensor.h:410's spelling, unchanged.

// Reacts to a hostile found in a box around the vehicle.


// inc/ssLocoTerrain.h:321/:332 and inc/ssLocoState.h:350/:357 already
// carry BOTH of these, identically, and nothing defines them.  Same spellings, same parameter
// types, no fifth and sixth alias.

// NO existing spelling anywhere -- inc/ssSensorNet.h:412 has only the VA as a macro.
// __cdecl because it is handed to m_qsort as a function pointer, and this project
// builds with -pr (which makes __fastcall the default).
Int32 __cdecl compareSensorContacts( const void *a, const void *b );


//=============================================================================================
// Everything this tu calls. Nothing is stubbed.
//=============================================================================================

// -- already spelled, and one of them already defined --------------------------------------
bool  teamsHostile( UInt8 aMask, UInt8 bMask );
                                                             //   inc/ssPartDestruction.h:275, and
                                                             //   ssTeamRelation.cpp
                                                             //   Defines it -- including the
                                                             //   both-masks-non-zero guard, which
                                                             //   is what both original sites emit
                                                             //   ssPartDestruction.h
// Spelled as ssSpawnHooks.cpp:250 defines it: the name is callVehicleScript, it is
// variadic, and `fn` is a char** -- the callee dereferences it, and this file's site
// passes the address of a Vehicle member, one of fnResolve's thirteen char* slots.  The old
// spelling `ssInvokeTriggerFunction` named nothing that exists.  Full note in inc/ssAreaDetach.h.
const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );
                                                             // ssSpawnHooks.h:263
                                                             //   a getter that returns one member, a
                                                             //   generic getter.  The argument at
                                                             //   IS NOT A WeaponArray;
                                                             //   the VA is, so the spelling is
                                                             //   reused rather than duplicated

// -- NEW spellings.
WeaponArray *classifyTargetVisibility( SimObject *simMovement );
                                                             //   two members are read as integers
                                                             //   and divided

// -- the vtable slots.  No class in this tree owns the original vtable, so each is a free function
//    taking the receiver, spelled by slot. ----------
// a Damage slot is Damage::applyToEntry, a real virtual now.

// -- THE SimMovement leaves calls.  No spelling anywhere; the ssLt family owns
//    SimMovement in this tree, so they join it rather than starting a new prefix. -------------

// -- the global the comparator reads.  inc/ssSensorNet.h:417 already declares it and explicitly
//    does NOT define it; this file does not define it either.  It is written once per
//    completed sweep from the sensor record and read here twice.  It is the
//    Sweeping VEHICLE'S TEAM MASK: it is the first argument to the hostility test and the
//    contact's own field is the second. ---------------------------------------------------------
extern "C" UInt8 gSSSensorQueryByte;

#endif
