//
// ssArmorSubsystem.cpp -- the armor subsystem module of the original: the record's constructor,
// the repair/redistribute pass and the damage-spread filter that read it, bindArmor, the armour type registry
// with its find-or-create, and the unit's static initialiser.
//
#include <ssSubsystemQueries.h>
#include <simBase.h>
#include <new.h>
#include <m_random.h>
#include <aiBayesNet.h>
#include <ssDamage.h>
#include <ssSubsystemRecords.h>
#include <ssSubsystemState.h>
#include <damage.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleDefClasses.h>
#include <ssVehicleClass.h>

// Clears three fields: [+0], byte [+4], byte [+5].
SSVehArmorRecord::SSVehArmorRecord()
{
   component = 0;
   repairEnabled = 0;
   balanceEnabled = 0;
}

//---------------------------------------------------------------------------------------------
//
//   SSArmorSubsystemRecord::applyWeaponSpreadModifiers   344 code + 0 align + 16 pool = 360 real bytes
//
//   See inc/ssDamage.h for the convention, the two coefficient sets, and why the
//   name is kept even though nothing here is a spread.
//
//---------------------------------------------------------------------------------------------

// The armor definition's fields, as this body reads them.  The first five were
// derived from the data side; the second set and the count are new here.
enum
{
   SS_ARMOR_DEF_D_DEFAULT   = 0x00c,   // channel D, when the material tag matches no row
   SS_ARMOR_DEF_A2          = 0x0b4,   // second-set channel A
   SS_ARMOR_DEF_A1          = 0x0b8,   // first-set  channel A  (Collision, Concussion)
   SS_ARMOR_DEF_C2          = 0x0c0,   // second-set channel C
   SS_ARMOR_DEF_C1          = 0x0c4,   // first-set  channel C  (Electrical)
   SS_ARMOR_DEF_B2          = 0x0cc,   // second-set channel B
   SS_ARMOR_DEF_B1          = 0x0d0,   // first-set  channel B  (Fire, Thermal)
   SS_ARMOR_DEF_ROW_SECOND  = 0x0d8,   // row i: + 12*i
   SS_ARMOR_DEF_ROW_FIRST   = 0x0dc,   // row i: + 12*i
   SS_ARMOR_DEF_ROW_TAG     = 0x0e0,   // row i: + 12*i  -- the key the scan matches
   SS_ARMOR_DEF_ROW_COUNT   = 0x150    // Int32, re-read from the definition on every loop pass
};

enum
{
   SS_ARMOR_DEF_ROW_STRIDE  = 0x00c
};

// The floor.  0.1f, and it is in the pool AND as an immediate.  Damage is never less than
// a tenth effective, whatever the coefficients say.
#define SS_ARMOR_RESIST_FLOOR   0.1f


//=============================================================================================
//
//   "findClosestSubsystemInArc"   627 bytes
//
//=============================================================================================
//
// There is no arc and nothing is found.  The vehicle's armor subsystem sub-object -- this
// function's first argument -- is what the body works on: one pass over the damage-entry vector, then
// a repair, then a transfer.
//
//   * the winner is the entry with the greatest (maximum - current) hit points
//   * arm one, gated on repairEnabled, repairs it at the component's repair rate per second
//   * arm two, gated on balanceEnabled, moves hit points into it from the fullest entry at
//     the component's balance rate per second, capped at HALF the difference between the two
//   * *outFlag says whether the packed per-entry damage state word changed, which is what the
//     caller turns into a replication mask bit
//
// A name that fits: repairAndRedistributeArmor.
//
// Four things the original code does that an "OBVIOUSLY EQUIVALENT" rewrite does not:
//
// (1) THE TWO IN-loop rejects are `break`, NOT `continue`.  Both jump to
//     the first instruction after the loop -- not to the step.  One disabled or
//     unpopulated entry makes every later entry invisible.  `continue` would repair a part the
//     original game leaves alone and would look more correct.
//
// (2) THE HALF-THE-difference cap is recomputed, not assigned.  The first test computes the cap and
//     compares it; a second test computes it again, from fresh loads, when it wins.  Both reach the
//     same value in the original image because nothing writes between them.  Written twice anyway.
//
// (3) THE ENTRY'S ARMOR RECORD IS RE-read at every use.
//     There are seven separate loads of it where one
//     would do.  Kept, for the reason ssVehicleTick.cpp already gives about the same idiom.
//
// (4) The count is re-read every iteration and the base pointer with it.
//     Nothing in the loop can grow the vector, and the original code does not assume that.
//
// And one hazard that is reproduced rather than guarded.  The code assigns `winner = lowEntry`
// when lowLevel < winnerLevel, and lowEntry can still be null: it is only ever set alongside
// lowLevel, which starts at 1e11.  With finite values 1e11 is never below a hit-point total and the
// branch cannot be taken with a null lowEntry -- but `<` is TRUE for a NaN under this compiler, so
// a NaN winnerLevel takes it and arm two then dereferences null.  No guard added, on
// inc/ssSubsystemEnable.h's stated reason; recorded so nobody adds one by accident either.
//
// THE 1e11 AND -1e11 sentinels are immediate stores, not pool
// loads: 0x51ba43b7 and 0xd1ba43b7.  So is the -1.0f.  The function's only pool is
// the 0.001f and the 0.5f in its nine surplus bytes.
//@ 0x0040e89c
bool SSArmorSubsystemRecord::repairAndBalance( ESDamage *damage, UInt8 *outFlag, float delta )
{
   float bestHighLevel;
   float winnerLevel;
   float lowLevel;
   float bestHeadroom;
   Damage::Component *highEntry;
   Damage::Component *lowEntry;
   float amount;
   Damage::Component *winner;
   Int32 i;
   bool  acted;
   UInt32 before;

   *outFlag = 0;                                               // before any return

   // Both enable bytes, in original order; neither set means nothing to do at all.
   if( !repairEnabled && !balanceEnabled )
      return false;

   bestHighLevel =  -1.0f;
   winnerLevel   =   1.0e11f;
   lowLevel      =   1.0e11f;
   bestHeadroom  =  -1.0e11f;                                  // immediate 0xd1ba43b7
   highEntry     = 0;
   lowEntry      = 0;
   winner        = 0;

   VectorPtr<Damage::Component *> *regions = &damage->regionVec;
   for( i = 0; i < regions->size(); i++ )
   {
      Damage::Component *e = (*regions)[ i ];

      if( e->queued != 0 || e->armor == 0 )
         break;

      if( e->armor->max - e->armor->cur > bestHeadroom )
      {
         //          Three more reads of the armor record and the headroom computed a second time.
         winnerLevel  = e->armor->cur;
         bestHeadroom = e->armor->max
                      - e->armor->cur;
         winner       = e;
      }
      else if( e->armor->cur < lowLevel )
      {
         // The entry being displaced from the low slot is offered to the high slot --
         // which is how the second-lowest can end up as the donor when there are only two entries.
         if( lowEntry != 0 )
         {
            if( lowLevel > bestHighLevel )
            {
               bestHighLevel = lowLevel;
               highEntry     = lowEntry;
            }
         }
         lowLevel = e->armor->cur;
         lowEntry = e;
      }
      else
      {
         if( e->armor->cur > bestHighLevel )
         {
            bestHighLevel = e->armor->cur;
            highEntry     = e;
         }
      }
   }

   if( winner == 0 )
      return false;

   acted  = false;
   before = damage->packRegionDamageStates();

   if( repairEnabled != 0 )
   {
      amount = component->repairRate * delta;

      if( winnerLevel + amount > winner->armor->max )
         amount = winner->armor->max - winnerLevel;

      winnerLevel = amount + winnerLevel;

      if( amount > SS_AI_EPSILON )
      {
         //          The float is pushed negated and the callee cleans it up, with no
         //          restore after the call.  A negative damage application is a repair.
         damage->applyToEntry( winner, -amount );
         acted = true;
      }

      // After the repair, the low entry can be worse off than the repaired winner;
      // when it is, IT becomes the recipient for arm two.  See the null hazard above.
      if( lowLevel < winnerLevel )
      {
         winner      = lowEntry;
         winnerLevel = lowLevel;
      }
   }

   if( highEntry != 0 && balanceEnabled != 0 )
   {
      amount = component->balanceRate * delta;

      if( winnerLevel + amount > winner->armor->max )
         amount = winner->armor->max - winnerLevel;

      // Half the difference.  Moving more would overshoot past equality and the pair
      // would oscillate; a transcription that dropped the cap passes every test where the two
      // entries are far apart.
      if( ( highEntry->armor->cur - winner->armor->cur ) * SS_AI_HALF < amount )
         amount = ( highEntry->armor->cur
                  - winner->armor->cur ) * SS_AI_HALF;
                                                               // recomputed

      if( amount > SS_AI_EPSILON )
      {
         damage->applyToEntry( winner, -amount );
         damage->applyToEntry( highEntry, amount );
         acted = true;
      }
   }

   // The flag is "did the packed damage-state word MOVE", not "did we do something":
   // arm one can spend a rate and change no state at all, and then the caller does not replicate.
   *outFlag = (UInt8) ( before != damage->packRegionDamageStates() );
   return acted;
}


//@ 0x0040eb18
float SSArmorSubsystemRecord::applyWeaponSpreadModifiers( float *damage, Int32 materialTag,
                                    float cap, float spread,
                                    float wA, float wB, float wC, float wD )
{
   float overflow;

   // NO DEFINITION: the whole damage comes back as the overflow and the
   // caller's damage is zeroed (a raw dword read and an integer zero store).
   if( !component )
   {
      overflow = *damage;

      *( (Int32 *) damage ) = 0;
      return overflow;
   }

   // The material row scan; the count is re-read through the this on
   // every pass and a third time for the `matched` test.
   Int32 i;

   for( i = 0; i < component->specialRowCount; i++ )
      if( component->specialRows[ i ].projectileId == materialTag )
         break;

   const bool matched = i < component->specialRowCount;

   // THE resistance, first coefficient set.
   float resist = ( wA * component->concussiveEffective )
                + ( wB * component->thermalEffective )
                + ( wC * component->electricalEffective );

   if( matched )
      resist = ( wD * component->specialRows[ i ].effective ) + resist;
   else
      resist = ( wD * component->channelDDefault ) + resist;

   // The >= test is false for a NaN, so a NaN resistance takes the floor.
   if( !( resist >= SS_ARMOR_RESIST_FLOOR ) )
      resist = SS_ARMOR_RESIST_FLOOR;

   // THE absorption, second coefficient set.  No default arm: an unmatched material adds nothing.
   float absorb = ( wA * component->concussiveShrug )
                + ( wB * component->thermalShrug )
                + ( wC * component->electricalShrug );

   if( matched )
      absorb = ( wD * component->specialRows[ i ].shrug ) + absorb;

   // The sample is remapped in its own slot and then multiplies the absorption.
   spread = ( spread + 1.0f ) * 0.5f;
   absorb = spread * absorb;

   // `fsubr`: *damage - absorb.
   *damage -= absorb;

   // The >= test is false for a NaN, so a NaN lands on the clamp; an integer store of zero.
   if( !( *damage >= 0.0f ) )
      *( (Int32 *) damage ) = 0;

   // `fdivr`: *damage / resist; the floor above makes it safe.
   *damage /= resist;

   // Strict greater-than; a NaN returns 0.0f and leaves *damage alone.
   if( *damage > cap )
   {
      // The excess is multiplied back by `resist`, so the overflow is in the units the damage had before the divide.
      overflow = ( *damage - cap ) * resist;

      *( (Int32 *) damage ) = *( (const Int32 *) &cap );     // a raw dword copy of the cap
   }
   else
      overflow = 0.0f;

   return overflow;
}

//----------------------------------------------------------------------------
// The armour registry { count, capacity, block, array }, and its records -- what ssBindArmorSlot
// searches and what the Damage's armor record points at, so that applyWeaponSpreadModifiers filters a hit
// instead of returning it whole.  The record is the SAME object the component registry
// holds for the armour (registerOrReplaceEntry gets it and the registry's current-entry slot is set to it), so the
// Info1/Info2 handlers fill its common fields; this file keeps its own ComponentInfo rows as before
// and the arms write the record itself (DatPlugin, ssDatPlugin.cpp).
//
//   findOrCreateTableEntry: scan count (re-read each pass) for an array entry whose key matches; none:
//     operator new of one record, flagged as an armour with its header cleared, append (count+1, resize past capacity).
//   newArmor (id 97):  key = atol(argv1); rec = findOrCreate(key); store the key and the in-use flag;
//     clear the projectile row count; atof argv3..11 fill the shrug, efficiency, RCS_MOD, reAlloc and
//     regen fields (Con/Elec/Thrm shrug, Con/Elec/Thrm eff, RCS_MOD, reAlloc, regen); mark it complete;
//     registerOrReplaceEntry(key, rec); the registry's current-entry slots are set to rec.
//   armorInfoSpecial:  n = the projectile row count, post-incremented, on the registry's current entry; row n
//     holds atol(argv1) projectile id, atof(argv2) shrug, atof(argv3) effective.
//   Info1: two atol fields, four strcpy'd strings, one more atol.
//   Info2: an atol, tech 1/2/4/7, two atof, size 0..4, one more atof
//     (the Damage column -- the channel-D default, SS_ARMOR_DEF_D_DEFAULT).
// Divergences, stated: the record is zero-filled (the original memdll operator new is not; no reader
// of an armour record reads a byte these handlers leave unwritten); the four strings are bounded at
// 32 bytes (the original strcpy is not; the gaps between them are 32); the array grows by doubling
// (the original tVector by its block of 5 -- capacity is read by nothing but the grow test).
//----------------------------------------------------------------------------
VectorPtr<ArmorDefinition *> gSsArmorRegistry;

//@WRITTEN 0x0040ec80 SSArmorSubsystemRecord::bindArmor
void SSArmorSubsystemRecord::bindArmor( Int32 key )
{
   component = 0;
   for( Int32 i = 0; i < gSsArmorRegistry.size(); i++ )
      if( key == gSsArmorRegistry[ i ]->id )
      {
         component = gSsArmorRegistry[ i ];
         break;
      }
   if( component )
   {
      repairEnabled = component->repairRate > 1.0e-4f;
      balanceEnabled = component->balanceRate > 1.0e-4f;
   }
   else
   {
      repairEnabled = 0;
      balanceEnabled = 0;
   }
}

//@WRITTEN 0x0040ed04 armorFindOrCreate
void *armorFindOrCreate( Int32 key )          // extern "C" by inc/ssLoadoutSlot.h
{
   for( Int32 i = 0; i < gSsArmorRegistry.size(); i++ )
      if( key == gSsArmorRegistry[ i ]->id )
         return gSsArmorRegistry[ i ];

   ArmorDefinition *rec = new ArmorDefinition;                             // size 0x160, the head constructor in line (= 0, = 1)
                                                                         // nothing else is cleared, as in the original
   gSsArmorRegistry.push_back( rec );
   return rec;
}
