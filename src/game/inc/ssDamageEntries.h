#ifndef _SSDAMAGEENTRIES_H_
#define _SSDAMAGEENTRIES_H_

//
// ssDamageEntries.h -- the damage / loadout entry table surgery, recovered from Starsiege.exe.
//
// Include after simBase.h (or base.h + types.h): the scalar names come from types.h.
//
// What this file is not. It does not re-declare SSCodeTable and it does not re-implement
// findEntryByCode -- both live in ssTimeSlice.h / ssTimeSlice.cpp and are USED here, which is why
// SSEntryTable embeds an SSCodeTable at the place the original object keeps that shape.
#include <ssTimeSlice.h>
#include <ssDamage.h>

//---------------------------------------------------------------------------------------------
// The original entry, at original offsets -- and why it is a second entry struct.
//
// ssDamage.h's Damage::Component is deliberately packed and deliberately partial: four members, with
// offsetof(queued) == 12 against the original 0x20.  Its own comment says raw-offset transcriptions
// cannot be pointed at one.  Every function in batch B is raw-offset arithmetic over a dozen fields
// apiece, so it needs a record that carries all of them.
//
// SSEntryRec is also logical, not layout-COMPATIBLE.  The comments give the original offset of each
// member; the C layout is whatever the compiler chooses.  Nothing here may be memcpy'd onto a live
// vehicle, and nothing here may be handed to a routine that reads the entry's flag word by hand.  What it
// buys is that all sixteen fields these five functions touch have ONE name apiece in this tree.
//
// It is correct as written and the marker above is the fix. Three things were measured before
// that was concluded, because an opt-out is permanent silence and a wrong one is worse than the
// divergence it replaces:
//
//   1.  Nothing addresses this struct by a fixed number.  No sizeof, no offsetof, no memcpy of a
//       BODY (the four memmoves in the .cpp all move pointer arrays), no bitstream read or write
//       of one, and no cast of a pointer obtained from original memory.  Every instance in the
//       tree is `new`ed or stack-allocated by the rebuild.  Where the original raw flag-word offset
//       genuinely had to be read, the tree declared `struct CaePilot_ { UInt8 bytes[0x24]; }` and
//       wrote down why.
//
//   2.  The comments are right about the original record, corroborated by a source sharing no
//       basis with the disassembly they were transcribed from.  A live gdb read of a fresh
//       Adjudicator's Pelvis entry agrees field for field:
//       key 1, code 1, parent -1 ("-1 for none", on an entry with no parent),
//       a tag id, the max/current pair, three zeroed dwords, a node index,
//       zero, weight exactly 1.0f (`weight`, which the table's vtable resets to 1.0f),
//       a pointer.  It also reads two further dwords, 0 and -1 -- the two dwords of the "missing
//       gap".  They are real original fields this model does not carry, which is what a model is.
//
//   3.  The stride is 0x58 and every claim fits.  The same live read measured the entry block's
//       stride at 0x58 from two entries whose keys and maxima were independently known.  The
//       highest claim here is the last field.  The struct compiles to 0x40, which is smaller than its own
//       highest claim -- and that, not a gap, is why the gate's size filter could not excuse it.
//
// What would make this marker wrong: any of the four in (1) appearing in a later batch.  If one
// does, the marker must come off and the record must be laid out at 0x58 -- not padded partway.
//
// The relation to Damage::Component, so the two are never confused:
//     Damage::Component::key      == SSEntryRec::key
//     Damage::Component::maxHits  == SSEntryRec::maxHits
//     Damage::Component::curHits  == SSEntryRec::curHits
//     Damage::Component::queued   == SSEntryRec::destroyed
// -- a strict subset.  The two structs are not interchangeable and no conversion is provided,
// because providing one would invite exactly the mistake ssDamage.h warns about.
//
// They are separate members here because the original code reads separate offsets, not because a
// difference was observed.
struct SSEntryLink;

struct SSEntryRec
{
   Int32          key;              // the `< 0x37` gate in ssRemoveEntryByCode
   Int32          code;             // findEntryByCode's index key; duplicates are normal
   Int32          parent;           // index into the table's entries[], -1 for none
   Int32          typeTag;          // the receiver filters on == 0x49d80
   float          maxHits;
   float          curHits;
   UInt8          destroyed;        // ssDamage.h's `queued`; set == destroyed and enqueued
   UInt8          counted;          // this entry is counted in SSEntryTable::countedEntries
   Int32          partId;           // matched against the caller's part id
   Int32          slot;             // index into SSEntryTable::slots, not a key
   Int32          nodeIndex;        // matched against the source's resolved node index
   Int32          cursor;           // round-robin over { self } U links, in the repair path
   float          weight;           // reset to 1.0f by the table
   // ssDamage.h's record: current, then maximum -- and its owner is an entry
   // Pointer, which the repair receiver forwards to exactly as it forwards to a link's owner.
   // That is the original counterpart of SSRegionArmor::structure, a member ssDamage.h invented
   // from a live measurement; the two derivations share no basis.
   SSRegionArmor *armor;
   Int32          linkCount;        // Vector<SSEntryLink*> count
   Int32          linkAlloc;        // .. capacity.  Carried for shape; unused here.
   SSEntryLink  **links;            // .. data
};

// An attached SUB-ITEM.  Heap records, one per attachment, owned by the entry's link vector.  Read
// three independent ways and they agree: removeLoadoutEntryByCode matches on `**link == entry`,
// sumActiveMountDrain accumulates the link's current into the current sum and its maximum into the MAXIMUM
// sum, and the repair receiver (a virtual) raises the link's current toward its maximum.
struct SSEntryLink
{
   SSEntryRec *owner;
   float       cur;
   float       max;
};


//---------------------------------------------------------------------------------------------
// B3 -- the packed two-bit damage state of every region.
//
// It is not a sum and nothing drains.  Two sums are accumulated only
// so that one can be divided by the other; the quotient is a health fraction, and the return value
// is a bit field of two-bit health levels, one per region, entry 0 in the highest bits.
//
// THE ratio, per region, is the region's whole condition and not just its structure:
//
//     ( curHits + armor->curArmor + 0.5 * SUM link.cur )
//     -------------------------------------------------
//     ( maxHits + armor->maxArmor + 0.5 * SUM link.max )
//
// The armor term is added only when the region has an armor record AND the table's armorGate is
// non-null AND *armorGate is non-null.  The 0.5 is a pool constant.
//
// The two thresholds are 0.33f and 0.66f, both pool constants
// and both exact IEEE singles (0x3EA8F5C3 and 0x3F28F5C3).  Comparisons are
// strictly greater, and an unordered result falls to the LOW state.
//
//     destroyed flag set   -> 0        ratio <= 0.33  -> 1
//     0.33 < ratio <= 0.66 -> 2        ratio  > 0.66  -> 3
//
// Two independent confirmations that the width is 2 and the order is this way round, neither of
// which is this function:
//   * packMountDrainTotal is four instructions and writes the result with
//     writeInt( stream, value, regionCount * 2 ).
//   * applyChangedTwoBitStates consumes it from i = regionCount-1 DOWN to 0, taking
//     the low two bits each step -- which is the order this function shifts them in.
enum
{
   SS_ENTRY_STATE_DESTROYED = 0,       // the destroyed flag, before any arithmetic
   SS_ENTRY_STATE_CRITICAL  = 1,       // ratio <= 0.33
   SS_ENTRY_STATE_DAMAGED   = 2,       // 0.33 < ratio <= 0.66
   SS_ENTRY_STATE_HEALTHY   = 3        // ratio  > 0.66
};

#define SS_ENTRY_STATE_LOW       0.33f
#define SS_ENTRY_STATE_HIGH      0.66f

// The repair budget's leftover, written by Damage::resetWeaponChargeState and
// read back by tryConsumeSubsystemCharge.
extern float ssEntryBudgetLeftOver;

//---------------------------------------------------------------------------------------------
// allocEntryArrayOfSize.  Included with batch B and dead in the original
// GAME; see the .cpp.
class SSEntryByteArray
{
public:
   UInt8  count;                    // stored as a BYTE
   UInt8 *bytes;

   SSEntryByteArray();               // bytes = 0 (count is left as it was)
   ~SSEntryByteArray();
   void alloc( Int32 n );
};


#endif
