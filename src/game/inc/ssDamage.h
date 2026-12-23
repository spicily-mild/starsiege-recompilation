#ifndef _SSDAMAGE_H_
#define _SSDAMAGE_H_

#include <tVector.h>

//
// The vehicle damage table: its layout, keying and health ratio (how a hit becomes an amount and how
// damage propagates between parts is not modelled here).
//
//    Damage object   embedded in the vehicle
//      count of entries
//      array of pointers to entries
//      The code-index dirty flag        } shared with ssTimeSlice.h's SSCodeTable --
//      The code -> position index       } findEntryByCode walks exactly this shape
//
//    entry
//      key, MAXIMUM hit points, current hit points
//
// The ratio is health: hasEntryWithCode returns current/max, so countLiveEntriesInTable's
// `> 0.0` test counts parts still alive. Keys repeat: a live Adjudicator's 28 entries are 12 structural
// parts at keys 0..11, four weapons at key 54, armor and servos at 64..67 and eight loadout
// components at key 69; the reverse index holds one position per key, so a lookup returns the last
// duplicate (no `break`). Maximum hit points are newComponent's fourth argument.

// Every entry any herc carries is a original 0x50-byte entry (`push 0x50`),
// written by the constructors (ssDamageCtor.cpp). The bytes between
// the members are named in ssDamageCtor.h (SSDamageEntryOffsets). The original Vector header,
// 16 bytes, as the original lays it out; named for the constructor that writes it because the element
// type is not visible from here.
template <class T>
struct SSPodVector                  // the original Vector<T> header (count, capacity, block size, flags, array), POD
{
   Int32  count;
   Int32  capacity;
   Int16  blockSize;
   Int16  flags;        // the resize sets this to 1
   T     *array;
   Int32  size() const;   // the inline Vector<T>::size() the original readers use
};

template<class T> inline Int32 SSPodVector<T>::size() const
{
   return count;
}

#include <ssDamageDecl.h>

// The 12-byte record an entry's attached vector holds, and its armor points at
// (buildShapeNodeAndSequenceLists): { containee entry, cur, max }. cur and
// max are float values, but the original code copies them as dwords, so the writers use the bits.
// (ssDamageEntries.h's SSEntryLink is the same record against the logical SSEntryRec.)
class Damage::Configuration
{
public:
   Damage::Component *containee;
   float cur;   // == max at creation; the repair paths store and copy it as a dword
   float max;   // row fraction x the containee's max, or the hit-point bits
   Configuration() { cur = 0.0f; }
};



//---------------------------------------------------------------------------------------------
//
// A scripted hit does not land on one entry. damageObject( id, amount ) on a fresh Adjudicator:
//
//     500 -> key 64: -375.00,  each of twelve region armor pools: -31.25
//     200 -> key 64: -150.00,  each of twelve region armor pools: -12.50
//
// SS_DAMAGE_POOL_SHARE of the amount comes off the global pool entry (key 64) and the same share is
// spread evenly across the per-region armor pools; the total is not conserved (1.5 * amount leaves
// the armor). Nothing else moves.
//
// The original applier (a Damage virtual), recursing through itself:
//
//     if( entry destroyed )  return;                  // already destroyed -> skipped entirely
//     if( ctx ) { share = amount * ctx->poolShare; amount -= share; taken = share;
//                 amount *= ctx->armorScale; }
//     armor = entry's armor record;
//     if( armor && armor current > 0.0f )  ... apply to armor ...
//     else if( ctx && ctx->armorScale > 0.01f )  amount /= ctx->armorScale;
//
// The armor record holds an owner, a current value and a maximum; a destroyed entry is skipped, so it
// stays queued for the walk to pull off. The armor arm calls applyWeaponSpreadModifiers, which dots
// the four channel weights with the armor definition's resistance coefficients:
//
//     channel A (Collision, Concussion)     channel B (Fire, Thermal)
//     channel C (Electrical)                channel D default
//     channel D per-material, keyed by a tag table in the definition
//     resist floored at 0.1f
//
// So the 0.75 is a field on the armor definition, not a constant in the image; the armor
// definition's record is not located in the original data, so the measured share stays.
//---------------------------------------------------------------------------------------------

// Key 67 is named "Pilot" in the original component table; it is not the death predicate (the walk's
// key-67 arm took no hit on a lethal kill). Used as a placeholder trigger only.
// the delay on the key-67 arm's scheduled event.
#define SS_DAMAGE_KEY_WEAPON       54      // one entry per mounted weapon

// A bound for caller-supplied queues, this project's and not the original's (the original destroyed
// queue is a vector that resizes). The live Adjudicator's table is 28 entries.

//---------------------------------------------------------------------------------------------
// Per-region armor. Every damage region carries its own armor pool, separate from the global one:
// printArmorAndShieldStatus reads it through the entry's armor record, a small record holding an
// owner, a current value and a maximum.
class SSRegionArmor
{
public:
   float curArmor;
   float maxArmor;

   // The structure entry this region's armor protects. Once curArmor reaches zero the same share
   // goes here instead. Null for a region whose structure entry is not modelled.
   Damage::Component *structure;

   // The structure entry's links (count and data) and its round-robin cursor.
   // buildShapeNodeAndSequenceLists: one 12-byte link per newConfiguration row whose containee is not
   // Armor -- { containee entry, cur, max = row value x containee maxHits }; the Armor row becomes the
   // armor record instead.
   enum { MAX_LINKS = 4 };
   Int32          nLinks;
   Damage::Component *linkEntry[ MAX_LINKS ];
   float          linkCur  [ MAX_LINKS ];
   float          linkMax  [ MAX_LINKS ];
   Int32          cursor;               // zero on a fresh vehicle

   // A view, not a copy. When non-null, this region is the original entry it points at (a region entry
   // of the Damage object) and ssDamageApply reads and writes that entry's own records instead of the
   // fields above: the armour record { owner, cur, max }, the link Vector of { entry, cur, max }, and the
   // cursor.  ssHercRegionViews builds these; the fields above stay for flat test fixtures, which leave
   // this null.
   Damage::Component *shipped;

   SSRegionArmor() : curArmor( 0.0f ), maxArmor( 0.0f ), structure( 0 ), nLinks( 0 ), cursor( 0 ),
                     shipped( 0 )
   {
      for( Int32 i = 0; i < MAX_LINKS; i++ )
         { linkEntry[i] = 0;  linkCur[i] = 0.0f;  linkMax[i] = 0.0f; }
   }
};

// Distributes `amount` over the entries by the rule above, subtracting from curHits in place.
// Returns the total actually subtracted. Everything floors at zero (a herc killed by damageArea(
// 60000) ends with its armor pool at exactly 0.00; under damageObject the pool stops at 38.76).
// Three phases:
//   1. armor      the pool term and the region term, while region armor lasts
//   2. crossover  regions exhaust at different times, smallest pool first, because every region
//                 loses the same amount and their maxima differ
//   3. structure  a region whose armor is gone puts its share into its structure entry instead
//
// The original stops changing once the limbs are destroyed (32000 cumulative damage reaches a fixed
// point); this keeps subtracting. `regions` may be null, and then only the pool term is applied,
// which is not what the original does.

// One SSRegionArmor view per region entry of the Damage object whose kind is <= 0x0b, in
// component-row order (the constructor pushes them onto the region vector); the kind-0x36 weapon
// entries are left to ssDamageApply's weapon pass.

// A region's armour, through the view when there is one. 0 when the entry has no armour record.

// The region armor maxima: region armor max = structural max * ( global armor max / SUM of structural maxima ).



//===============================================================================================
// applyWeaponSpreadModifiers. 344 code + 16 pool = 360 bytes, a leaf (no calls).
//===============================================================================================
//
// There are two coefficient sets, one field apart, and the table rows are 12 bytes because they carry both:
//
//     first set   channels A, B, C, the channel D default, then the table's first column
//     second set  the fields one dword below, no default, the table's second column
//     the table has a count, and a tag per row
//
// When the material tag matches no row, the first sum takes its channel-D term from the default and
// the second sum takes no channel-D term at all; a symmetric default would
// change every hit whose material is not in the table.
//
//     resist  = wA*A1 + wB*B1 + wC*C1 + wD*(matched ? row.first : default)
//     resist  = max( resist, 0.1f )                          // NaN takes the floor
//     absorb  = wA*A2 + wB*B2 + wC*C2 + (matched ? wD*row.second : 0)
//     absorb *= ( spread + 1.0f ) * 0.5f                     // a [-1,1] sample remapped to [0,1]
//     *damage = max( *damage - absorb, 0.0f )
//     *damage = *damage / resist
//     if( *damage > cap ) { overflow = (*damage - cap) * resist ; *damage = cap ; }
//     else                  overflow = 0.0f
//     return overflow
//
// An in-place armor filter on a damage amount, plus the part that did not fit under the cap,
// returned in pre-division units.  The stack arguments, left to right, are cap, spread, wA, wB, wC
// and wD; the callee pops them all.
// Returns a float in ST(0). 0.1f is in the pool (the compare operand) and an immediate (the stored value).

#endif
