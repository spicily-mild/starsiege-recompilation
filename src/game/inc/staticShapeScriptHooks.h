//
// staticShapeScriptHooks.h -- the structure script-hook chain, transcribed from Starsiege.exe.
//
// The refresh is not a free, despite its name in the database.  It frees the six name buffers and then RE-resolves
// all six by calling fnLookup six times, then clears the dirty flag.  Read as a pure free it makes
// executeServerScriptCommand -- which dereferences one of those slots on the very next instruction -- look like a
// use-after-free.  There is none: the pointer read afterwards is the one the refresh just installed.  It
// re-populates SIX.
//
// The chain is FnLookup -> StaticShape::lookupScriptFunction, the refresh ->
// StaticShape::refreshStructureScriptHooks,
// and ExecuteServerScriptCommand -> StaticShape::runStructureScript.  The class is StaticShape (Ghidra names its
// constructor constructDebrisShape and its destructor ~StaticShape).
#ifndef _SSSCRIPTHOOKS_H_
#define _SSSCRIPTHOOKS_H_

#include <simBase.h>


//---------------------------------------------------------------------------------------------
// The six slots.
//
// The order below is the original order twice over: it is the order of the six name operands, and it is the
// order the six literals occupy in .data.  It is confirmed a third time by use -- each of the six call sites
// fires exactly one slot, and the site's own job matches the slot's name:
//
//    onAdd        inside onAdd
//    onAttacked   inside handleDamageEvent
//    onEnabled    inside onAdd, immediately after onAdd's own hook
//    onDisabled   inside markShapeDamagedOnce
//    onDestroyed  inside shapeFlagsChanged
//    onScan       inside runScanScript
enum
{
   SSStructureOnAdd       = 0,
   SSStructureOnAttacked  = 1,
   SSStructureOnEnabled   = 2,
   SSStructureOnDisabled  = 3,
   SSStructureOnDestroyed = 4,
   SSStructureOnScan      = 5,
   SSStructureScriptSlotCount = 6
};


//---------------------------------------------------------------------------------------------
// fnLookup: StaticShape::lookupScriptFunction( fn, name, result ), the same shape as Vehicle::lookupVehicleScript.
// The object is the receiver (every call site passes `this`); the only thing the body uses it for is its class name,
// className, a per-instance string read from the mission file.  Until r312c this declaration took the string, which
// made every call site load the class name itself where the original sites pass `this`.
//
// The body is a byte-for-byte copy of the engine's own SimTrigger::fnLookup (common/Sim/Code/simTrigger.cpp),
// where the same load is spelled `className`: the second copy of this function in the image differs only in operands
// (two "::" literals, seven call targets and the field offset), never in an opcode.  Its frame is the
// `char function[256]` that source declares.
//
// The three blocks, in order, each stopping as soon as a name resolves:
//     "<name>::<fn>"       if name is non-null
//     "<className>::<fn>"  if nothing matched yet and className is non-null
//     "<fn>"               if nothing matched yet
// Each is tested with Console->isFunction and, on a hit, strnew'd into *result.


//---------------------------------------------------------------------------------------------
// THE script-HOOK block -- original layout, offset-mapped (the struct's start = the block's start).
//
// Grouped into one struct because the original class groups them: the constructor writes all eight
// words in one run and the destructor frees the six slots in one run.
// StaticShape holds ONE member of this type.  The two
// hook arguments sit inside the block in the original object (the id and the attacker, between the
// resolve flag and className), so they are members here too: every hook is fired with the id
// string as argv[1], and onAttacked/onDestroyed with the last attacker as argv[2].
struct SSStructureScriptHooks
{
   // The dirty flag.  The constructor sets it; onAdd sets it again on the server ONLY (after the isServer test);
   // refreshStructureScriptHooks() clears it.  The whole refresh is gated on it,
   // so a clean object skips all six lookups.
   bool  refreshPending;

   // original: the last General/Collision attacker (handleDamageEvent).
   // The constructor zeroes it last.
   SimObjectId lastAttackerId;

   // This object's own id, rendered decimal: onAdd writes it with
   // `itoa( id, buffer, 10 )`.  Eight bytes: className follows and bounds it (the constructor stores 0 there).
   // The former [12] ran into className.
   char  objectIdText[ 8 ];

   // original: the class name.  Not owned by this struct, and that is deliberate rather than an oversight:
   // ~StaticShape frees two other members and the six slots and does NOT free the class name.
   // Whether that is a original leak or an unowned pointer is NOT recovered, so this struct does
   // neither -- it does not free it, and it does not pretend to own it.  The holder assigns it.
   const char *className;

   // original: the six hook slots. Owned; freed by the destructor and by refreshStructureScriptHooks().
   char *hookFunctions[ SSStructureScriptSlotCount ];

   // No constructor: the block is written inline at the end of the owner's constructor, so
   // StaticShape::StaticShape stores these members itself.

   // No destructor: the six operator delete[] sit in the owning object's own
   // destructor body (StaticShape::~StaticShape), ahead of its member destructors.
};

#endif
