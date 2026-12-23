#ifndef _SSVEHICLEAILOAD_H_
#define _SSVEHICLEAILOAD_H_
class Vehicle;
class CampaignState;
class SSCampaignRoster;
template<class T> class Vector;

//
// ssVehicleAiLoad -- loadVehicleAiAndAmbient, 1,211 real bytes, 290 instructions.
//
// Its call site in initSpawnedVehicle is guarded on
// `SimManager::getManager(1) == vehicle->[0x44]` -- server ONLY. The other caller is
// setAiProfileAndReload.
//
// The json span is 1228; the real extent is 1211, ending at the final `ret`. The 17 bytes
// the span over-reaches are this routine's own constant pool -- four
// floats, read below. Disassembling to the json span turns those four floats into instructions.
//
// What it actually does, and how the two prior descriptions of it fare
// ====================================================================
//
// Measured against the disassembly:
//
//   * The earlier reading is right on every checkable claim.  Seven DeltaTimers, back to back,
//     stride 0x10.  Four Bayes networks.  The scale is
//     0x2f800000, which is 2^-32 exactly -- read out of the image, not copied from
//     the note.
//
//   * its fraction is off, in the direction that matters least.  The volume half is not a third of
//     the function, it is a sixth: 211 of 1,211 bytes.  The seven timers are 856 bytes -- 71% of
//     the routine is the timer seeding alone.
//
//   * The earlier reading is wrong about the file, and this is the substantive correction.  Nothing here
//     Reads a file.  The SimVolume is MOUNTED: SimVolume::open ends in
//     ResourceManager::addVolume(fileName), which registers an archive with the resource manager so
//     that later loads can find entries inside it.  No byte of its content is touched here.
//
//   * neither note mentions the fifth thing it does: when the vehicle has a weapon array
//     it hands createScaledInstanceRecord a scale factor off the resolved record's
//     the last of them.  33 bytes, at the very end, and it is a real behaviour.
//
//   * "independent random phases" is exactly right, and the Tribes engine's own source says why
//     without knowing about Starsiege: Core/code/timer.cpp:81 -- "the startScale member allows the
//     timer to be started sometime within the first period, instead of immediately.  This is useful
//     for staggering timers (e.g. by random(0.0, 1.0)) better ai behavior."
//
// These are those seven, and this routine is where they are given their periods.
//
//   * DeltaTimer::set writes period from a stack float, repeat
//     from a byte register, tripped = 0, and elapsed = period * the other stack float.  That is
//     `float elapsed; float period; bool repeat; Int32 tripped` -- inc/timer.h's DeltaTimer,
//     member for member, and it is 0x10 bytes.
//
//   * A neighbouring member zeroes elapsed, repeat and tripped and leaves period alone.
//     It is not a BlockStream reset: a stream position is not a BYTE.
//
//   * Timer::reset really does write only qpcStart or
//     gtcStart: a byte test, then either QueryPerformanceCounter into qpcStart or
//     GetTickCount into gtcStart.  qpcFreq is untouched.  A different class entirely.
//
// The four bayes networks are four separate original functions and are transcribed
// ===============================================================================
//
// The four calls each take a filename from a different offset of
// the vehicle definition, stride 0x20:
//
//    loadTargetingBayesNet   binds Range, Weapon_Lock, Weapon_Ready
//    loadPilotSkillBayesNet   binds Veteran, Rookie, armed, unarmed, Right,
//                                                Straight, targetLeftBody, targetRightBody, ...
//    loadDetectionBayesNet   binds TrgtYes, TrgtNo, TFYes, Undetected,
//                                                Detected, Targetuers1/2/n, ...
//    loadAggressionBayesNet   binds agrHi, agrLo, imArmed, imUnarmed, fitHi,
//                                                fitLo, retreat
//
// They are Vehicle members (ssVehicleAiLoad.cpp, just below the routine) and are called
// from it directly.
//
// The routine is now the member Vehicle::loadVehicleAiAndAmbient
// =======================================================================
//
// The original routine is __fastcall with one argument, this, and reaches its SimManager through
// this->manager. It returns the resolved entry record, re-read at the end.
// It used to be a free function taking the manager as a parameter and reading
// through byte offsets; that divergence is gone. The record is a CampaignState
// with recordId, soundVolName, the volume pointer and the ten
// aiFactors.
#include <types.h>
#include <m_random.h>


//---------------------------------------------------------------------------------------------
// The two containers the routine reads are the original globals themselves: the campaign roster
// gCampaignRoster (findCampaignEntryByField) and the pilot data-block
// category gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_PILOT ].


//---------------------------------------------------------------------------------------------
// The global Random.  29 call sites across the game layer, the Vehicle
// Constructor among them, so it is a game-layer global and not this
// routine's own.  It lives in .bss on the original image and this file cannot see who seeds it, so
// the definition here uses inc/m_random.h's default seed and that is a known divergence.  When a TU
// that owns the game-layer globals appears, this definition is the one to delete.
extern Random ssGameRandom;


#endif // _SSVEHICLEAILOAD_H_
