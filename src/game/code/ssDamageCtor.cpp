//
// ssDamageCtor.cpp -- the Damage constructor, the damage applier, the repair
// receiver and the entry list's maintenance.
//
#include <ssSubsystemQueries.h>
#include <grdFile.h>                 // its default-argument literals (.dtb .dtf .sae) open the unit's string pool
#include <simAction.h>

#include <ssDamageEntries.h>
#include <ssDamageMaterials.h>


// The public entry points keep their `void *` signatures (symbol names, callers); the objects are
// read through these casts, not typed locals: an extra live pointer changes bcc32's allocation.

#include <ssShapeNodes.h>
#include <simTagDictionary.h>
#include <ssPartDestruction.h>
#include <ssAreaDetach.h>
#include <ssVehicleClass.h>
#include <ssProjectileDefinitionStore.h>

// _ftol: Borland's __ftol truncates toward zero; the cast emits the same call.
static inline Int32 sFtol( long double v ) { return (Int32) v; }



// The damage component names: 56 { code, name } pairs. The table order is not code order ("weapon"
// sits between topPod and tankHead); the first match wins, so the order is kept.
static const struct { Int32 code; const char *name; } g_ssDamageComponentCodes[] =
{
   { 0x00, "head" },           { 0x01, "pelvis" },         { 0x02, "leftPod" },
   { 0x03, "rightPod" },       { 0x04, "leftThigh" },      { 0x05, "rightThigh" },
   { 0x06, "leftLeg" },        { 0x07, "rightLeg" },       { 0x08, "leftCalf" },
   { 0x09, "rightCalf" },      { 0x0a, "leftFoot" },       { 0x0b, "rightFoot" },
   { 0x0c, "topPod" },         { 0x36, "weapon" },         { 0x0d, "tankHead" },
   { 0x0e, "body" },           { 0x0f, "leftTread" },      { 0x10, "leftTreadB" },
   { 0x11, "rightTread" },     { 0x12, "rightTreadB" },    { 0x13, "rearTread" },
   { 0x14, "centerTread" },    { 0x15, "bumper" },         { 0x16, "cargoA" },
   { 0x17, "cargoB" },         { 0x1a, "tankLeftPod" },    { 0x1b, "tankRightPod" },
   { 0x1c, "tankLeftPod2" },   { 0x1d, "tankRightPod2" },  { 0x18, "topPodA" },
   { 0x19, "topPodB" },        { 0x1e, "leftLegA" },       { 0x1f, "leftLegB" },
   { 0x20, "leftLegC" },       { 0x21, "rightLegA" },      { 0x22, "rightLegB" },
   { 0x23, "rightLegC" },      { 0x24, "flyerHead" },      { 0x25, "flyerBody" },
   { 0x26, "leftWing1" },      { 0x27, "leftWing2" },      { 0x28, "rightWing1" },
   { 0x29, "rightWing2" },     { 0x2a, "leftEngine1" },    { 0x2b, "leftEngine2" },
   { 0x2c, "rightEngine1" },   { 0x2d, "rightEngine2" },   { 0x2e, "flyerLeftFoot1" },
   { 0x2f, "flyerLeftFoot2" }, { 0x30, "flyerRightFoot1" },{ 0x31, "flyerRightFoot2" },
   { 0x32, "tail" },           { 0x40, "armor" },          { 0x41, "leftServos" },
   { 0x42, "rightServos" },    { 0x43, "pilot" },
};

// The table's own length, read by the lookups.
static Int32 g_ssDamageComponentCodeCount = (Int32) ( sizeof( g_ssDamageComponentCodes ) / sizeof( g_ssDamageComponentCodes[0] ) );
// The writable damage name table: 55 records of 32 bytes, segmented by vehicle
// class (which is why names repeat): 0..12 biped herc, 13..23 ground vehicle, 24..35 second
// walker, 36..50 flyer, 51..52 collision.
char g_ssDamageRegionNames[ SS_DAMAGE_NAME_TABLE_ROWS ][ SS_DAMAGE_NAME_WIDTH ] =
{
   "head",            //  0
   "Pelvis",          //  1
   "Left_Pod1",       //  2
   "Right_Pod1",      //  3
   "Left_Thigh",      //  4
   "Right_Thigh",     //  5
   "Left_Leg",        //  6
   "Right_Leg",       //  7
   "Left_Calf",       //  8
   "Right_Calf",      //  9
   "Left_Foot",       // 10
   "Right_Foot",      // 11
   "Top_Pod",         // 12
   "head",            // 13
   "Body",            // 14
   "Left_Tread",      // 15
   "Left_TreadB",     // 16
   "Right_Tread",     // 17
   "Right_TreadB",    // 18
   "Rear_Tread",      // 19
   "Tread",           // 20
   "Bumper",          // 21
   "cargoA",          // 22
   "cargoB",          // 23
   "Top_PodA",        // 24
   "Top_PodB",        // 25
   "Left_Pod1",       // 26
   "Right_Pod1",      // 27
   "Left_Pod2",       // 28
   "Right_Pod2",      // 29
   "Left_LegA",       // 30
   "Left_LegB",       // 31
   "Left_LegC",       // 32
   "Right_LegA",      // 33
   "Right_LegB",      // 34
   "Right_LegC",      // 35
   "head",            // 36
   "Body",            // 37
   "Left_WingA",      // 38
   "Left_WingB",      // 39
   "Right_WingA",     // 40
   "Right_WingB",     // 41
   "Left_PodA",       // 42
   "Left_PodB",       // 43
   "Right_PodA",      // 44
   "Right_PodB",      // 45
   "Left_FootA",      // 46
   "Left_FootB",      // 47
   "Right_FootA",     // 48
   "Right_FootB",     // 49
   "Tail",            // 50
   "coll0",           // 51
   "coll1",           // 52
   "",                // 53
   "Weapon",          // 54
};

// The leftover of the repair budget spend (written by Damage::resetWeaponChargeState);
// tryConsumeSubsystemCharge zeroes it, calls out, and reads it back as how much was not consumed.
float ssEntryBudgetLeftOver = 0.0f;

Random gSsDamageApplierRandom736EAC;


TS::Material g_ssDamageMaterials[ SS_NUM_DAMAGE_MATERIALS ];
UInt8 g_ssDamageMaterialsInitialized = 0;


// The push is an inline taking the entry by value.
static inline void pushEntry( Damage::Component *c, VectorPtr<Damage::Component *> &v ) { v.push_back( c ); }


// The allocator three original callers inline: the Damage::Component constructor supplies the
// shared Vector and field initialization; each caller fills the fields of its source row.
static inline Damage::Component *damageNewEntry( void )
{
   return new Damage::Component;
}


// The entry state setter used by the changed-two-bit-state callback: a zero value
// enqueues the entry once in the destroyed queue; a nonzero byte clears the queued latch and
// stores (byte / 255) * maxHits. The reciprocal is an 80-bit constant because the original
// multiplies through extended precision before the final float store.
#define kSSDamageEntryByteScale ( 1.0L / 255.0L )   // a literal in the code pool after the function, not a _DATA object


// The region and aux lists (ssShapeNodes.h) are Vector<Vector<int> *>; this unit is their only
// user, so it emits the instance the image needs.
template class Vector< Vector<int> * >;


enum { SS_UNKNOWN_NAME_TAG = IDSTR_UNKNOWN };   // the tag string the damage names fall back to

// The damage table's reader; its writer is ESDamage::packObjectState. The 5-bit health
// fraction the writer sends as cur / max * 30 + 0.5.
static inline float healthFromWire( Int32 q ) { return q / 30.0f; }

static inline void tickDamageTouch( Damage *damage, Damage::Component *entry )   // inline, as in the original
{
   if( entry->changed == 0 )
   {
      damage->changedCount++;
      entry->changed = 1;
   }
}


// Component name to its code; the reverse follows.
//@WRITTEN 0x00463814 damageFindComponentCode
Int32 damageFindComponentCode( const char *name )
{
   for( Int32 i = 0; i < g_ssDamageComponentCodeCount; i++ )
      if( !stricmp( g_ssDamageComponentCodes[i].name, name ) )
         return g_ssDamageComponentCodes[i].code;
   return -1;
}

// Component code to its name, "none" for a code the table lacks.
//@ 0x0046384c
const char *damageComponentName( Int32 code )
{
   for( Int32 i = 0; i < g_ssDamageComponentCodeCount; i++ )
      if( g_ssDamageComponentCodes[i].code == code )
         return g_ssDamageComponentCodes[i].name;
   return "none";
}

// A ratio, not a predicate: entry ? current / max : 0.
//@WRITTEN 0x00463870 Damage::hasEntryWithCode
float Damage::hasEntryWithCode( Int32 code )
{
   Damage::Component *entry = findEntryByCode( code );
   if( entry )
      return entry->curHits / entry->maxHits;
   return 0.0f;
}

//@WRITTEN 0x0046388c Damage::collectCodesAbove0x3f
// The code of every entry whose code is above 0x3f (the non-character bindings), in entry order; the vector is emptied first.
void Damage::collectCodesAbove0x3f( Vector<int> &out )
{
   out.clear();
   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      int code = entryVec[ i ]->code;
      if( code > 0x3f )
         out.push_back( code );
   }
}

//@WRITTEN 0x004638dc Damage::isKeyMapped
// Damage::isKeyMapped: rebuild the code index when it is dirty, then test the code's slot.
bool Damage::isKeyMapped( Int32 code )
{
   if( codeTableDirty )
   {
      memset( slotByCode, -1, SS_DAMAGE_CODE_SLOTS );
      for( Int32 i = 0; i < entryVec.size(); i++ )
         slotByCode[ entryVec[ i ]->code ] = (UInt8) i;
      codeTableDirty = 0;
   }
   return (Int32) (signed char) slotByCode[ code ] != -1;
}

//@WRITTEN 0x0046392c Damage::findEntryByCode
// Damage::findEntryByCode: the same index rebuild, then the entry of the code's
// slot (0 when unmapped). The code is not bounds-checked, as in the original.
Damage::Component *Damage::findEntryByCode( Int32 code )
{
   if( codeTableDirty )
   {
      memset( slotByCode, -1, SS_DAMAGE_CODE_SLOTS );
      for( Int32 i = 0; i < entryVec.size(); i++ )
         slotByCode[ entryVec[ i ]->code ] = (UInt8) i;
      codeTableDirty = 0;
   }

   Int32 k = (Int32) (signed char) slotByCode[ code ];
   return k == -1 ? 0 : entryVec[ k ];
}

void Damage::collectEntriesInCodeRange( Int32 lo, Int32 hi, Vector<int> *out )
{
   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      Damage::Component *e = entryVec[ i ];
      if( e->code < lo || e->code > hi || !e->queued )
         continue;
      out->push_back( ( entryVec[ i ] )->code );
   }
}

// Resolves each entry's cross references and clears the dirty byte, unconditionally, at the outer
// loop's exit (set on append by appendShapeNodePair).  The pair vector's stride is eight and both
// bounds are re-read each pass.
//@WRITTEN 0x00463a0c Damage::refresh
void Damage::refresh()
{
   for( Int32 i = 0; i < this->entryVec.size(); i++ )
   {
      Damage::Component *e = this->entryVec[ i ];

      // -1 means no pair; the fixup is skipped, not the entry rejected.
      if( e->pairIndex != Damage::Component::NoPair )
         e->partId = this->slotVec[ e->pairIndex ].partId;

      // A key of -1 skips the second pass for this entry and leaves its link index untouched.
      const Int32 key = e->linkedCode;

      if( key == -1 )
         continue;

      // Seeded to -1 before the scan, so not found leaves -1 behind.
      e->linkedIndex = Component::NoLinkedIndex;

      // A linear search over the same vector; the first match wins.
      for( Int32 j = 0; j < this->entryVec.size(); j++ )
      {
         Damage::Component *f = this->entryVec[ j ];

         // Re-reads the member rather than reusing `key`.
         if( e->linkedCode == f->code )
         {
            e->linkedIndex = j;
            break;
         }
      }
   }

   this->dirty = 0;
}

// The destroy (a virtual of the base).  Marks the entry destroyed and queues it, applies an armor
// and each link's remaining hit points to their owners and zeroes them, then destroys every entry
// whose parent is this one.
//@WRITTEN 0x00463a74 Damage::destroyEntry
void Damage::destroyEntry( Damage::Component *entry )
{
   if( entry->queued != 0 )
      return;

   entry->curHits = 0.0f;
   entry->queued = 1;
   this->destroyedVec.push_back( entry + 0 );

   if( entry->armor && entry->armor->cur > 0.0f )
   {
      apply( entry->armor->containee, 0, entry->armor->cur, 0, 1 );
      entry->armor->cur = 0.0f;
   }

   for( Int32 j = 0; j < entry->attached.size(); j++ )
   {
      Damage::Configuration *link = entry->attached[ j ];
      if( link->cur > 0.0f )
      {
         apply( link->containee, 0, link->cur, 0, 1 );
         link->cur = 0.0f;
      }
   }

   // A code of -1 has no children.
   if( entry->code != -1 )
   {
      for( Int32 i = 0; i < entryVec.size(); i++ )
      {
         Damage::Component *child = entryVec[ i ];
         if( child->linkedIndex != Component::NoLinkedIndex
             && entry == entryVec[ child->linkedIndex ] )
            destroyEntry( child );
      }
   }
}

// The applier; callers write damage->apply( entry, ctx, amount, type, count ).  A destroyed entry
// returns at once.  A context takes its share of the amount off the top.  The armor arm filters
// the amount through applyWeaponSpreadModifiers with per-channel weights (the context's, or
// one-hot by type) and passes the armor's share on to its owner.  The structure arm then spends
// what was taken on a round-robin slot: the entry's own hit points (overflow destroys it and
// carries on to the parent) or one of its links.
//@WRITTEN 0x00463b7c Damage::apply
void Damage::apply( Damage::Component *entry, SSProjectileDefinitionRecord *ctx,
                          float amount, Int32 type, Int32 count )
{
   if( entry->queued != 0 )
      return;

   float amt   = amount;
   float taken = 0.0f;

   if( ctx != 0 )
   {
      const float share = amt * ctx->impactChannels[ 5 ];
      amt  -= share;
      taken = share + taken;
      amt   = ctx->impactChannels[ 7 ] * amt;
   }

   this->anyChanged = 1;

   Damage::Configuration *armor = entry->armor;
   if( armor != 0 && armor->cur > 0.0f )
   {
      if( !entry->changed )
      {
         changedCount++;
         entry->changed = 1;
      }

      float wA, wB, wC, wD;
      if( ctx != 0 )
      {
         wA = ctx->impactChannels[ 0 ];
         wB = ctx->impactChannels[ 2 ];
         wC = ctx->impactChannels[ 1 ];
         wD = ctx->impactChannels[ 3 ];
      }
      else
      {
         wA = wB = wC = wD = 0.0f;
         switch( (UInt32) type )
         {
            case SimDamageEvent::Collision: case SimDamageEvent::Concussion:  wA = 1.0f;  break;
            case SimDamageEvent::Fire: case SimDamageEvent::Thermal:  wB = 1.0f;  break;
            case SimDamageEvent::Electrical:  wC = 1.0f;  break;
            default:  wD = 1.0f;  break;
         }
      }

      Damage::Configuration *a = entry->armor;
      float frac = 0.0f;
      if( a->max > 0.0f )
         frac = a->cur / a->max;
      frac = frac / (float) count;

      const float excess = this->armorRecord->applyWeaponSpreadModifiers( &amt,
                                                         ctx ? ctx->id : -1,
                                                         a->cur, frac,
                                                         wA, wB, wC, wD );

      a->cur -= amt;
      apply( a->containee, ctx, amt, type, 1 );
      amt = excess;
   }

   if( ctx != 0 && ctx->impactChannels[ 7 ] > 0.01f )
      amt /= ctx->impactChannels[ 7 ];

   taken = amt + taken;
   // Darkstar's Random::getInt( min, max ): its `register int range = max - min` is the copy original spills.
   const Int32 start = gSsDamageApplierRandom736EAC.getInt( 0, entry->attached.size() );

   while( taken > 0.0f )
   {
      Int32 slot = 0;
      const Int32 old = entry->repairCursor;
      entry->repairCursor++;
      if( old != 0 )
         slot = ( entry->repairCursor + start ) % ( entry->attached.size() + 1 );

      if( slot == 0 )
      {
         float rem = entry->curHits - taken;
         if( !( rem > 1.0f ) )
            rem = 0.0f;

         if( rem > 0.0f )
            entry->curHits -= taken;
         else
         {
            const float over = taken - entry->curHits;
            entry->curHits = 0.0f;
            destroyEntry( entry );
            if( over > 0.0f && entry->linkedIndex != Component::NoLinkedIndex )
               apply( this->entryVec[ entry->linkedIndex ],
                                  ctx, over, type, 1 );
         }

         if( !entry->changed )
         {
            changedCount++;
            entry->changed = 1;
         }
         return;
      }
      else
      {
         Damage::Configuration *link = entry->attached[ slot - 1 ];
         if( taken < link->cur )
         {
            link->cur -= taken;
            apply( link->containee, ctx, taken, type, 1 );
            return;
         }
         if( link->cur > 0.0f )
         {
            const float v = link->cur;
            link->cur = 0.0f;
            apply( link->containee, ctx, v, type, 1 );
            taken -= v;
         }
      }
   }
}

// The repair receiver: a filtered entry is skipped; a destroyed entry is revived first and appended
// to the restored queue; then, while the amount remaining is above zero, a round-robin slot picks
// the entry's own hit points, one of its links, or finally its armor.  A link arm never reduces
// the remaining amount: it is the recursion that consumes it.
//@WRITTEN 0x00463ee8 Damage::repair
void Damage::repair( Damage::Component *entry, float *remaining, UInt8 filter )
{
   if( filter != 0 && entry->tag == IDMNT_NANO_L )
      return;

   if( entry->queued != 0 )
   {
      entry->queued = 0;
      this->restoredVec.push_back( entry + 0 );
   }

   while( *remaining > 0.0f )
   {
      Int32 slot = entry->repairCursor++ % ( entry->attached.size() + 1 );

      if( slot == 0 )
      {
         float gap = entry->maxHits - entry->curHits;
         if( !( *remaining > gap ) )
         {
            entry->curHits = *remaining + entry->curHits;
            *remaining = 0.0f;
            this->anyChanged = 1;
            if( !entry->changed )
            {
               changedCount++;
               entry->changed = 1;
            }
            return;
         }
         else if( !( gap == 0.0f ) )
         {
            *remaining -= gap;
            entry->curHits = entry->maxHits;
            this->anyChanged = 1;
            if( !entry->changed )
            {
               changedCount++;
               entry->changed = 1;
            }
         }

         if( entry->linkedIndex != Component::NoLinkedIndex )
            repair( this->entryVec[ entry->linkedIndex ],
                                remaining, filter );
         break;
      }
      else
      {
         Damage::Configuration *link = entry->attached[ slot - 1 ];
         float lgap = link->max - link->cur;
         if( !( *remaining > lgap ) )
         {
            link->cur = *remaining + link->cur;
            repair( link->containee, remaining, filter );
            return;
         }
         link->cur = link->max;
         repair( link->containee, remaining, filter );
      }
   }

   if( !entry->armor )
      return;
   Damage::Configuration *armor = entry->armor;

   float agap = armor->max - armor->cur;
   if( !( agap == 0.0f ) )
      if( !entry->changed )
      {
         changedCount++;
         entry->changed = 1;
      }

   if( !( *remaining > agap ) )
   {
      armor->cur = *remaining + armor->cur;
      repair( armor->containee, remaining, filter );
      return;
   }
   armor->cur = armor->max;
   repair( armor->containee, remaining, filter );
}

// Moves `amount` of hit points out of an entry's armor record and its owner, and latches two
// touched bytes, bumping a counter on the damage object once per newly touched record.  The armor
// pointer is re-read at each use; the two latches are independent, the owner's tested and set first.
//@WRITTEN 0x004640e0 Damage::applyToEntry
void Damage::applyToEntry( Damage::Component *entry, float amount )
{
   entry->armor->cur -= amount;
   entry->armor->containee->curHits -= amount;

   if( !entry->armor->containee->changed )
   {
      changedCount++;
      entry->armor->containee->changed = 1;
   }

   if( !entry->changed )
   {
      changedCount++;
      entry->changed = 1;
   }
}

// The distribution.  For each hit surface it marks each region whose part and node match once,
// walks a destroyed region up to its live parent, and applies the amount with the projectile
// definition's context.  Returns the anyChanged byte.  The frame is the declaration order: key, i,
// shape, ctx, marks, node, j.
//@WRITTEN 0x00464128 Damage::applyDamageToNodeParts
bool Damage::applyDamageToNodeParts( SimDamageEvent *ev, Int32 partId, float coneFactor )
{
   if( dirty != 0 )
      refresh();

   destroyedVec.clear();

   Int32 key;                                                         // an if/else, not a ternary initialiser
   if( partId == -1 )
      key = ev->collisionInfo->imageIndex;
   else
      key = partId;
   Int32 i;                                                           // one counter for the slot and the surface loop
   const TS::Shape *shape = 0;
   for( i = 0; i < slotVec.size(); i++ )
   {
      CollisionImageProfile &slot = slotVec[ i ];
      if( slot.partId == key )
      {
         if( slot.object )
            shape = &( (ESShapeInstance *) slot.object )->getShape();
         break;
      }
   }

   SSProjectileDefinitionRecord *ctx = 0;
   if( ev->projectileId > 0 )
      ctx = findProjectileDefinitionRecord( ev->projectileId );

   anyChanged = 0;

   Int32 *marks = new Int32[ regionVec.size() ];
   memset( marks, 0, regionVec.size() * 4 );

   for( i = 0; i < ev->collisionInfo->surfaces.size(); i++ )
   {
      Int32 node = ev->collisionInfo->surfaces[ i ].part;
      if( shape != 0 )
         node = shape->fObjects[ node ].fNodeIndex;
      else
         node = -1;

      for( Int32 j = 0; j < regionVec.size(); j++ )
      {
         Damage::Component *e = regionVec[ j ];
         if( e->partId != key || e->nodeIndex != node || marks[ j ] != 0 )
            continue;

         marks[ j ] = 1;

         // Walk up through destroyed entries to the first live parent.
         for( ;; )
         {
            if( e->queued != 0 )
            {
               if( e->linkedIndex == Component::NoLinkedIndex )
                  break;
               e = entryVec[ e->linkedIndex ];
            }
            else
            {
               Int32 count = ev->collisionInfo->surfaces.size();
               if( count == 0 )
                  count = 1;

               apply( e, ctx, coneFactor,
                      ev->damageType, count );
               break;
            }
         }
      }
   }

   delete [] marks;
   return anyChanged;
}

//@WRITTEN 0x00464318 Damage::hitRegionKey
Int32 Damage::hitRegionKey( SimDamageEvent *ev, Int32 want )
{
   if( ev->collisionInfo->surfaces.empty() )
      return -1;

   if( dirty != 0 )
      refresh();

   const Int32 key = ( want == -1 ) ? ev->collisionInfo->imageIndex : want;
   const TS::Shape *shape = 0;
   for( Int32 i = 0; i < slotVec.size(); i++ )
   {
      CollisionImageProfile &slot = slotVec[ i ];
      if( slot.partId == key )
      {
         if( slot.object )
            shape = &( (ESShapeInstance *) slot.object )->getShape();
         break;
      }
   }

   Int32 node = ev->collisionInfo->surfaces[ 0 ].part;
   if( shape != 0 )
      node = shape->fObjects[ node ].fNodeIndex;
   else
      node = -1;

   for( Int32 j = 0; j < regionVec.size(); j++ )
   {
      Damage::Component *region = regionVec[ j ];
      if( region->partId == key && region->nodeIndex == node )
         return region->code;
   }
   return -1;
}

// The signed budget.  A positive amount repairs the regions in order until it is used up (the
// leftover goes to ssEntryBudgetLeftOver); a negative one damages every region by an equal share,
// with no zero test on the region count.  A NaN amount enters the negative arm.  Returns the
// anyChanged byte as it is, so the type is the byte, not bool.
//@WRITTEN 0x004643d8 Damage::resetWeaponChargeState
UInt8 Damage::resetWeaponChargeState( UInt8 filter, float amount )
{

   if( dirty != 0 )
      refresh();

   destroyedVec.clear();
   restoredVec.clear();
   Int32 i = 0;
   anyChanged = 0;

   if( amount > 0.0f )
   {
      float remaining = amount;
      while( remaining > 0.0f && i < regionVec.size() )
      {
         Damage::Component *region = regionVec[ i++ ];
         repair( region, &remaining, filter );
      }
      ssEntryBudgetLeftOver = remaining;
   }

   if( amount < 0.0f )
   {
      float share = (float) fabs( (double) amount ) / (float) regionVec.size();

      for( i = 0; i < regionVec.size(); i++ )
         apply( regionVec[ i ], 0, share, 0, 1 );
   }

   return anyChanged;
}

// Appends a { part id, shape instance } pair to the pair vector and sets the dirty byte.
//@WRITTEN 0x004644b4 Damage::appendShapeNodePair
void Damage::appendShapeNodePair( Int32 partId, ESShapeInstance *shape )
{
   slotVec.increment();
   CollisionImageProfile &pair = slotVec.last();
   pair.partId = partId;
   pair.object = shape;
   dirty = 1;
}

Damage::Damage()
{
   dirty = 1;

   codeTableDirty = 1;

   changedCount = 0;

   isServer = 0;
   isLocal = 0;

   armorRecord = 0;

}

Damage::~Damage()
{
   while( entryVec.size() )
   {
      Damage::Component *e = entryVec.last();
      while( e->attached.size() )
      {
         delete e->attached.last();
         e->attached.decrement();
      }
      if( e->armor )
         delete e->armor;
      delete e;
      entryVec.decrement();
   }
}

// The first material index among every mesh face attached to a shape node.  The walk continues
// after the first face; there are no null or bounds guards.
//@WRITTEN 0x0046463c shapeNodeFirstMaterialIndex
Int32 shapeNodeFirstMaterialIndex( const TS::Shape *shape, Int32 node )
{
   Int32 material = Damage::Component::NoMaterial;
   const Vector<TS::Shape::Object> &objects = shape->fObjects;
   const VectorPtr<TS::Shape::Mesh *> &meshes = shape->fMeshes;

   for( Int32 objectIndex = 0; objectIndex < objects.size(); objectIndex++ )
   {
      if( objects[ objectIndex ].fNodeIndex != node )
         continue;

      const TS::CelAnimMesh *celMesh = dynamic_cast<const TS::CelAnimMesh *>( meshes[ objects[ objectIndex ].fMeshIndex ] );
      if( celMesh )
      {
         const Vector<TS::CelAnimMesh::Face> &faces = celMesh->fFaces;
         for( Int32 faceIndex = 0; faceIndex < faces.size(); faceIndex++ )
         {
            if( material == Damage::Component::NoMaterial )
               material = faces[ faceIndex ].fMaterial;
         }
      }
   }

   return material;
}

#define ENTRIES ( entryVec )
#define ENT( x ) ENTRIES[ x ]
#define PAIRS   ( slotVec )
#define REGIONS ( regionVec )
#define REG( x ) REGIONS[ x ]
// The region vector this removes from sets the width of the drain field in the ghost stream
// (packMountDrainTotal writes its count), so a removal that skipped it would desynchronise the
// receiving ghost.  The entry is not null-tested.  The pointer scan finds the last duplicate of a
// code and the region scan the first.
//@WRITTEN 0x004646f8 Damage::removeEntryByCode
void Damage::removeEntryByCode( Int32 code )
{
   Damage::Component *e = findEntryByCode( code );
   if( e->changed )
      changedCount--;

   int i;
   for( i = 0; i < ENTRIES.size(); i++ )
   {
      if( ENTRIES[ i ] != e )
         continue;
      ENTRIES.erase( &ENTRIES[ i ] );
      break;
   }

   if( e->key < SS_DAMAGE_ATTACHED_KIND )
   {
      int j;
      for( j = 0; j < ENTRIES.size(); j++ )
         if( ENT( j )->pairIndex == e->pairIndex )
            break;
      if( j == ENTRIES.size() )
      {
         PAIRS.erase( &PAIRS[ e->pairIndex ] );
         for( int k = 0; k < ENTRIES.size(); k++ )
            if( ENT( k )->pairIndex > e->pairIndex )
               ENT( k )->pairIndex--;
      }

      for( int r = 0; r < REGIONS.size(); r++ )
         if( REG( r )->code == code )
         {
            REGIONS.erase( &REGIONS[ r ] );
            break;
         }
   }

   for( i = 0; i < e->attached.size(); i++ )
      ::operator delete( e->attached[ i ] );

   for( i = 0; i < ENTRIES.size(); i++ )
   {
      VectorPtr<Damage::Configuration *> &links = ENT( i )->attached;
      for( int q = 0; q < links.size(); q++ )
         if( links[ q ]->containee == e )
         {
            ::operator delete( links[ q ] );
            links.erase( &links[ q ] );
            break;
         }
   }

   delete e;
   codeTableDirty  = 1;
   dirty = 1;
}
#undef ENTRIES
#undef ENT
#undef REG
#undef PAIRS
#undef REGIONS

//@WRITTEN 0x004649f4 Damage::linkShapeNode
void Damage::linkShapeNode( Damage::Component *entry )
{
   if( entry->key < SS_DAMAGE_ATTACHED_KIND )
   {
      entry->pairIndex = slotVec.size() - 1;

      if( slotVec[ entry->pairIndex ].object != 0 )
      {
         // The pair is re-read through the entry's index, then the shape.
         const TS::Shape *shape = &slotVec[ entry->pairIndex ].object->getShape();
         Int32 node = shape->findNode( (char *) g_ssDamageRegionNames[ entry->key ] );
         entry->nodeIndex = node;
         entry->material = shapeNodeFirstMaterialIndex( shape, node );
      }
      else
         entry->nodeIndex = Damage::Component::NoNode;

      pushEntry( entry, regionVec );
   }

   // Equal or unordered sets the latch.
   if( entry->curHits == 0.0f || entry->maxHits == 0.0f )
      entry->queued = 1;

   pushEntry( entry, entryVec );

   // Derived ESDamage virtual slot +4 (the base slot is a bare return).
   applyNodeMaterialOverride( entry );

   dirty = 1;
   codeTableDirty  = 1;
}

// Builds an entry from the arguments, links it, and optionally attaches a link record to the
// container named by linkToCode.
//@WRITTEN 0x00464acc Damage::createShapeRuntimeNode
void *Damage::createShapeRuntimeNode( Int32 code, Int32 kind, Int32 tag, float hitPoints, Int32 linkToCode,
                                      const char *displayText )
{
   Damage::Component *e = damageNewEntry();
   e->code      = code;
   e->key      = kind;
   e->displayText = displayText;
   e->linkedCode   = Component::NoLinkedCode;
   e->linkedIndex = Component::NoLinkedIndex;
   e->tag       = tag;
   e->maxHits = hitPoints;
   e->curHits = hitPoints;
   e->weight = 1.0f;
   linkShapeNode( e );

   if( linkToCode >= 0 )
   {
      Damage::Configuration *rec = new Damage::Configuration;
      rec->containee = e;
      rec->max = hitPoints;
      rec->cur = hitPoints;
      // Not null-tested, as in the original: a mount point naming a code with no entry faults here.
      Damage::Component *container = findEntryByCode( linkToCode );
      container->attached.push_back( rec );
   }
   return e;
}


// One console line per entry: its name, health percentage and (cur/max), and the armor's when it
// has one.  The name is the entry's tag string, else the region table's row for a region key, else
// the unknown tag.
//@WRITTEN 0x00464bdc Damage::printArmorAndShieldStatus
void Damage::printArmorAndShieldStatus( CMDConsole *console, SimManager *manager )
{
   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      Damage::Component *entry = entryVec[ i ];
      const char *name = SimTagDictionary::getString( manager, IDSTR_UNKNOWN );
      if( entry->tag != Component::NoTag )
         name = SimTagDictionary::getString( manager, entry->tag );
      else if( entry->key < 0x37 )
         name = g_ssDamageRegionNames[ entry->key ];
      float health = entry->curHits / entry->maxHits;
      if( entry->armor )
      {
         float armorHealth = entry->armor->cur / entry->armor->max;
         console->printf( "%s: %4.1f%% (%3.0f/%3.0f), armor: %4.1f (%3.0f/%3.0f)", name, 100.0f * health,
                          entry->curHits, entry->maxHits, armorHealth * 100.0f, entry->armor->cur, entry->armor->max );
      }
      else
         console->printf( "%s: %4.1f%% (%3.0f/%3.0f)", name, 100.0f * health, entry->curHits, entry->maxHits );
   }
}

// ESDamage::buildPartContainsDescription: for every entry it resolves the display
// name, the linked entry's name, and for an entry holding armor or attached parts builds the
// "   contains: ..." line in a local buffer. Nothing is printed or returned and the console
// argument is never read, as in the original. The "none" default is never read, but its initialiser
// keeps the literal in the string pool where the original has it.
//@WRITTEN 0x00464cf0 ESDamage::buildPartContainsDescription
void ESDamage::buildPartContainsDescription( CMDConsole *console, SimManager *manager )
{
   char list[ 1024 ];
   char line[ 1024 ];

   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      Damage::Component *entry = entryVec[ i ];

      const char *name = "none";
      name = SimTagDictionary::getString( manager, SS_UNKNOWN_NAME_TAG );
      if( entry->tag != Component::NoTag )
         name = SimTagDictionary::getString( manager, entry->tag );
      else if( entry->key < SS_DAMAGE_NAME_TABLE_ROWS )
         name = g_ssDamageRegionNames[ entry->key ];

      if( entry->linkedCode != Damage::Component::NoLinkedCode )
      {
         Damage::Component *linked = findEntryByCode( entry->linkedCode );
         if( linked->tag != Component::NoTag )
            name = SimTagDictionary::getString( manager, linked->tag );
         else if( linked->key < SS_DAMAGE_NAME_TABLE_ROWS )
            name = g_ssDamageRegionNames[ linked->key ];
      }

      if( entry->armor || entry->attached.size() > 0 )
      {
         if( entry->armor )
            strcpy( list, "   contains: armor" );
         else
            strcpy( list, "   contains:" );

         for( Int32 j = 0; j < entry->attached.size(); j++ )
         {
            Damage::Component *contained = entry->attached[ j ]->containee;
            const char *containedName = SimTagDictionary::getString( manager, SS_UNKNOWN_NAME_TAG );
            if( contained->tag != Component::NoTag )
               containedName = SimTagDictionary::getString( manager, contained->tag );
            else if( contained->key < SS_DAMAGE_NAME_TABLE_ROWS )
               containedName = g_ssDamageRegionNames[ contained->key ];
            sprintf( line, "%s , %s", list, containedName );
            strcpy( list, line );
         }
      }
   }
}

// The byte array's constructor and destructor.
// Defined out of line, so emitted here although nothing in
// the game calls them.
//@ 0x00464e68
SSEntryByteArray::SSEntryByteArray()
{
   bytes = 0;
}

//@ 0x00464e70
SSEntryByteArray::~SSEntryByteArray()
{
   delete[] bytes;
}

//@WRITTEN 0x00464e98 SSEntryByteArray::alloc
void SSEntryByteArray::alloc( Int32 n )
{
   const UInt8 c = (UInt8) n;
   count = c;
   bytes = new UInt8[ c ];
}

// The derived class's override, reached from Damage::linkShapeNode.
//@WRITTEN 0x00464eb4 ESDamage::applyNodeMaterialOverride
void ESDamage::applyNodeMaterialOverride( Damage::Component *entry )
{
   if( entry->pairIndex == Damage::Component::NoPair )
      return;

   if( !g_ssDamageMaterialsInitialized )
      initDamageMaterials();

   ESShapeInstance *instance = slotVec[ entry->pairIndex ].object;
   instance->setDamageMaterial( entry->material, g_ssDamageMaterials[ 0 ] );
}

// The base destroy runs, then the entry's material in the paired shape instance receives the black
// damage material.
//@WRITTEN 0x00464f10 ESDamage::destroyEntry
void ESDamage::destroyEntry( Damage::Component *entry )
{
   Damage::destroyEntry( entry );

   if( entry->material == Damage::Component::NoMaterial )
      return;

   ESShapeInstance *instance = this->slotVec[ entry->pairIndex ].object;
   if( instance )
      instance->setDamageMaterial( entry->material, g_ssDamageMaterials[ 3 ] );
}

//@WRITTEN 0x00464f6c initDamageMaterials
void initDamageMaterials( void )
{
   // The four records, unrolled: each colour is built in its own frame slot, then the record gets
   // index, colour, flags in that order.
   TS::RGB grey;
   grey.fRed = 0x87;  grey.fGreen = 0x87;  grey.fBlue = 0x87;  grey.fFlags = 0x00;
   g_ssDamageMaterials[ 0 ].fParams.fIndex = 0xfd;
   g_ssDamageMaterials[ 0 ].fParams.fRGB   = grey;
   g_ssDamageMaterials[ 0 ].fParams.fFlags = 0x202;

   TS::RGB yellow;
   yellow.fRed = 0xff;  yellow.fGreen = 0xff;  yellow.fBlue = 0x00;  yellow.fFlags = 0x00;
   g_ssDamageMaterials[ 1 ].fParams.fIndex = 0xfd;
   g_ssDamageMaterials[ 1 ].fParams.fRGB   = yellow;
   g_ssDamageMaterials[ 1 ].fParams.fFlags = 0x202;

   TS::RGB red;
   red.fRed = 0xff;  red.fGreen = 0x00;  red.fBlue = 0x00;  red.fFlags = 0x00;
   g_ssDamageMaterials[ 2 ].fParams.fIndex = 0xfd;
   g_ssDamageMaterials[ 2 ].fParams.fRGB   = red;
   g_ssDamageMaterials[ 2 ].fParams.fFlags = 0x202;

   TS::RGB black;
   black.fRed = 0x00;  black.fGreen = 0x00;  black.fBlue = 0x00;  black.fFlags = 0x00;
   g_ssDamageMaterials[ 3 ].fParams.fIndex = 0xfd;
   g_ssDamageMaterials[ 3 ].fParams.fRGB   = black;
   g_ssDamageMaterials[ 3 ].fParams.fFlags = 0x202;

   g_ssDamageMaterialsInitialized = 1;
}

// Weights go to 1.0f only when the server byte is clear; the armored count is rebuilt
// unconditionally; then the base refresh resolves the cross references and clears the dirty byte.
//@WRITTEN 0x00465040 ESDamage::refresh
void ESDamage::refresh()
{
   if( this->isServer == 0 )
      for( Int32 i = 0; i < this->entryVec.size(); i++ )
         entryVec[ i ]->weight = 1.0f;

   this->armoredCount = 0;
   for( Int32 j = 0; j < this->entryVec.size(); j++ )
      if( ( this->entryVec[ j ] )->armor != 0 )
         this->armoredCount++;

   Damage::refresh();
}

// Loop 1 builds an entry per component row (skipped when both flag bytes are clear and the kind is
// above the armor range) and links it.  Loop 2 turns each configuration row into a link record on
// its container (an armor record for the armor kind) and adds the row's value to the containee's
// weight.  The flag bytes are stored, then re-read per row.  The entry lookups are not null-tested:
// a row naming a code with no entry faults.
//@WRITTEN 0x0046509c ESDamage::buildShapeNodeAndSequenceLists
void ESDamage::buildShapeNodeAndSequenceLists( bool server, bool local,
                                             const Vector<ComponentDefinition> *components,
                                             const Vector<ConfigurationDefinition> *configurations )
{
   isServer = (UInt8) server;
   isLocal = (UInt8) local;

   Int32 i;
   for( i = 0; i < components->size(); i++ )
   {
      const ComponentDefinition *r = components->address() + i;

      if( !isServer && !isLocal
          && r->typeCode >= SS_DAMAGE_ATTACHED_KIND )
         continue;

      Damage::Component *e = damageNewEntry();
      e->key      = r->typeCode;
      e->code      = r->nameCode;
      e->linkedCode   = r->parentCode;
      e->linkedIndex = Component::NoLinkedIndex;
      e->tag       = r->stringTag;
      e->maxHits = r->hitPoints;
      e->curHits = r->hitPoints;
      linkShapeNode( e );
   }

   for( i = 0; i < configurations->size(); i++ )
   {
      const ConfigurationDefinition *c = configurations->address() + i;

      if( isServer || ( isLocal && c->containeeCode == SS_DAMAGE_ARMOR_KIND ) )
      {
         Damage::Component *containee = findEntryByCode( c->containeeCode );
         Damage::Component *container = findEntryByCode( c->containerCode );

         Damage::Configuration *rec = new Damage::Configuration;
         rec->containee = containee;
         rec->max = c->value * containee->maxHits;
         rec->cur = rec->max;

         if( containee->key == SS_DAMAGE_ARMOR_KIND )
            container->armor = rec;
         else
            container->attached.push_back( rec );

         containee->weight += c->value;
      }
   }
}

//@WRITTEN 0x00465290 ESDamage::setEntryDelay
void ESDamage::setEntryDelay( Damage::Component *entry, UInt8 value )
{
   if( value == 0 )
   {
      entry->curHits = 0.0f;
      if( entry->queued == 0 )
      {
         this->destroyedVec.push_back( entry + 0 );
         entry->queued = 1;
      }
   }
   else
   {
      entry->queued = 0;
      entry->curHits = (float) ( ( (long double) value * kSSDamageEntryByteScale ) *
                                 (long double) entry->maxHits );
   }
}

// The shape-instance cast is made even when the later ratio gates select no material row.
//@WRITTEN 0x004652fc ESDamage::drawOrForwardShapeNode
void ESDamage::drawOrForwardShapeNode( Damage::Component *entry,
                                              UInt8 healthByte,
                                              UInt8 materialSelector )
{
   if( entry->material == Damage::Component::NoMaterial )
   {
      setEntryDelay( entry, healthByte );
      return;
   }

   float reciprocal;
   float oldRatio;
   float newRatio;
   if( entry->armor != 0 )
   {
      reciprocal = 1.0f / ( entry->maxHits + entry->armor->max );
      oldRatio = ( entry->curHits + entry->armor->cur ) * reciprocal;
      entry->armor->cur = (float) ( (long double) materialSelector * ( 1.0L / 255.0L ) *
         (long double) entry->armor->max );
   }
   else
   {
      reciprocal = 1.0f / entry->maxHits;
      oldRatio = entry->curHits * reciprocal;
   }

   setEntryDelay( entry, healthByte );

   if( entry->armor != 0 )
      newRatio = ( entry->curHits + entry->armor->cur ) * reciprocal;
   else
      newRatio = entry->curHits * reciprocal;

   // The pair's object slot is named once per use and only the cast result is tested.
   ESShapeInstance *shape = dynamic_cast<ESShapeInstance *>( (TS::ShapeInstance *) slotVec[ entry->pairIndex ].object );
   if( shape == 0 )
      return;

   // Preserve the native ordered comparisons, including unordered behavior.
   if( !( newRatio >= oldRatio ) )
   {
      if( entry->queued != 0 && oldRatio > 0.0f )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 3 ] );
         return;
      }
      if( !( newRatio > SS_ENTRY_STATE_LOW ) && oldRatio > SS_ENTRY_STATE_LOW )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 2 ] );
         return;
      }
      if( !( newRatio > SS_ENTRY_STATE_HIGH ) && oldRatio > SS_ENTRY_STATE_HIGH )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 1 ] );
         return;
      }
   }
   else
   {
      if( newRatio > SS_ENTRY_STATE_HIGH && !( oldRatio > SS_ENTRY_STATE_HIGH ) )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 0 ] );
         return;
      }
      if( newRatio > SS_ENTRY_STATE_LOW && !( oldRatio > SS_ENTRY_STATE_LOW ) )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 1 ] );
         return;
      }
      if( newRatio > 0.0f && !( oldRatio > 0.0f ) )
      {
         shape->setDamageMaterial( entry->material, g_ssDamageMaterials[ 2 ] );
         return;
      }
   }
}

// The Damage table's writer; the reader is ESDamage::unpackObjectState.
//@WRITTEN 0x00465630 ESDamage::packObjectState
void ESDamage::packObjectState( BitStream *bs )
{
   if( dirty )
      refresh();

   ( (UInt32 &) packCounter )++;
   // Full every 200th record, or when more entries changed than
   // exist.
   const bool full = ( (UInt32 &) packCounter % 200 ) == 0 ||
                     entryVec.size() * 5 < changedCount * 5;
   // An entry's 5-bit health is written out four times (entry and armor, full and partial), none
   // through a helper: q = ftol( cur / max * 30.0f + 0.5f ), and a live entry never sends 0.
   // The entry array is re-read every iteration.
   if( bs->writeFlag( full ) )
   {
      (UInt32 &) packCounter = 1;
      bs->writeInt( entryVec.size(), 8 );
      for( Int32 i = 0; i < entryVec.size(); i++ )
      {
         Damage::Component *e = entryVec[ i ];
         e->changed = 0;
         Int32 q = sFtol( (long double) e->curHits / e->maxHits * 30.0f + 0.5f );
         if( q == 0 && !e->queued && e->curHits > 0.0f )
            q = 1;
         bs->writeInt( q, 5 );
         if( bs->writeFlag( e->armor != 0 ) )
            bs->writeInt( sFtol( (long double) e->armor->cur / e->armor->max * 30.0f + 0.5f ), 5 );
      }
   }
   else
   {
      bs->writeInt( changedCount, 7 );
      if( changedCount > 0 )
         for( Int32 i = 0; i < entryVec.size(); i++ )
         {
            Damage::Component *e = entryVec[ i ];
            if( !e->changed )
               continue;
            e->changed = 0;
            bs->writeInt( e->code, 7 );
            Int32 q = sFtol( (long double) e->curHits / e->maxHits * 30.0f + 0.5f );
            if( q == 0 && !e->queued && e->curHits > 0.0f )
               q = 1;
            bs->writeInt( q, 5 );
            if( bs->writeFlag( e->armor != 0 ) )
               bs->writeInt( sFtol( (long double) e->armor->cur / e->armor->max * 30.0f + 0.5f ), 5 );
         }
   }
   changedCount = 0;
}

//@WRITTEN 0x00465840 ESDamage::unpackObjectState
void ESDamage::unpackObjectState( BitStream *bs )
{
   if( dirty )
      refresh();
   destroyedVec.clear();

   if( bs->readFlag() )
   {
      Int32 count = bs->readInt( 8 );
      if( entryVec.size() != count )
      {
         // A table of another shape: consume the record and keep nothing.
         for( Int32 i = 0; i < count; i++ )
         {
            bs->readInt( 5 );
            if( bs->readFlag() )
               bs->readInt( 5 );
         }
      }
      else
      {
         for( Int32 i = 0; i < entryVec.size(); i++ )
         {
            Damage::Component *entry = entryVec[ i ];
            float health = healthFromWire( bs->readInt( 5 ) );
            if( bs->readFlag() )
            {
               float armor = healthFromWire( bs->readInt( 5 ) );
               drawOrForwardShapeNode( entry, 255.0f * health, 255.0f * armor );
            }
            else
               drawOrForwardShapeNode( entry, 255.0f * health, 0 );
         }
      }
   }
   else
   {
      changedCount = bs->readInt( 7 );
      for( Int32 i = 0; i < changedCount; i++ )
      {
         Damage::Component *entry = findEntryByCode( bs->readInt( 7 ) );
         if( entry ) {}   // the original code tests the entry here and keeps reading either way
         float health = healthFromWire( bs->readInt( 5 ) );
         if( bs->readFlag() )
         {
            float armor = healthFromWire( bs->readInt( 5 ) );
            if( entry )
               drawOrForwardShapeNode( entry, 255.0f * health, 255.0f * armor );
         }
         else if( entry )
            drawOrForwardShapeNode( entry, 255.0f * health, 0 );
      }
   }
}

// The unused 8-bit health codec: one byte per entry, 255 * cur / max truncated, and a second for
// an entry that carries an armor record.
//@WRITTEN 0x00465b44 ESDamage::packHealthBytes
void ESDamage::packHealthBytes( SSEntryByteArray *out )
{
   out->alloc( entryVec.size() + armoredCount );
   Int32 at = 0;
   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      Damage::Component *entry = entryVec[ i ];
      out->bytes[ at ] = (UInt8) ( entry->curHits / entry->maxHits * 255.0f );
      at++;
      if( entry->armor )
      {
         out->bytes[ at ] = (UInt8) ( entry->armor->cur / entry->armor->max * 255.0f );
         at++;
      }
   }
}

// The reader of those bytes (also unused).  A dirty table refreshes first, the destroyed queue is
// emptied, and every entry is handed to the state updater with its byte (and its armor's byte, or 0).
//@WRITTEN 0x00465bc8 ESDamage::unpackHealthBytes
Int32 *ESDamage::unpackHealthBytes( const SSEntryByteArray *in )
{
   if( dirty )
      refresh();
   destroyedVec.clear();
   destroyedVec.clear();
   Int32 at = 0;
   for( Int32 i = 0; i < entryVec.size(); i++ )
   {
      Damage::Component *entry = entryVec[ i ];
      if( entry->armor )
      {
         drawOrForwardShapeNode( entry, in->bytes[ at ], in->bytes[ at + 1 ] );
         at += 2;
      }
      else
         drawOrForwardShapeNode( entry, in->bytes[ at++ ], 0 );
   }
   return (Int32 *) &destroyedVec;
}

// The drain snapshot (two bits per region, from packRegionDamageStates) written in
// regionVec.size() * 2 bits; the reader is unpackVariableWidthIndex.  One caller, Vehicle::packUpdate.
//@WRITTEN 0x00465c64 ESDamage::packMountDrainTotal
void ESDamage::packMountDrainTotal( BitStream *bs ) const
{
   bs->writeInt( (Int32) packRegionDamageStates(), regionVec.size() * 2 );
}

// The width is the region count doubled; the value goes to the two-bit state updater.
//@WRITTEN 0x00465c84 ESDamage::unpackVariableWidthIndex
void __fastcall ESDamage::unpackVariableWidthIndex( BitStream *bs )
{
   applyChangedTwoBitStates( (UInt32) bs->readInt( regionVec.size() * 2 ) );
}

//@WRITTEN 0x00465ca4 ESDamage::applyChangedTwoBitStates
void ESDamage::applyChangedTwoBitStates( UInt32 newState )
{
   if( (UInt32) appliedState == newState )
      return;
   UInt32 oldState = appliedState;
   appliedState = newState;
   destroyedVec.clear();

   for( Int32 i = regionVec.size() - 1; i >= 0; i-- )
   {
      const UInt32 newPart = newState & 3;
      const UInt32 oldPart = oldState & 3;
      if( oldPart != newPart )
         switch( newPart )
         {
            case SS_ENTRY_STATE_DESTROYED:
               drawOrForwardShapeNode( regionVec[ i ], 0x00, 0 ); break;
            case SS_ENTRY_STATE_CRITICAL:
               drawOrForwardShapeNode( regionVec[ i ], 0x3f, 0 ); break;
            case SS_ENTRY_STATE_DAMAGED:
               drawOrForwardShapeNode( regionVec[ i ], 0x7f, 0 ); break;
            case SS_ENTRY_STATE_HEALTHY:
               drawOrForwardShapeNode( regionVec[ i ], 0xbf, 0 ); break;
         }
      newState >>= 2;
      oldState >>= 2;
   }
}

// Two bits per region, region 0 highest.  Destroyed is 0; otherwise ratio <= 0.33f is 1, <= 0.66f
// is 2, else 3, where ratio = (cur [+ armor cur] + 0.5 * sum of link cur) / (max [+ armor max] +
// 0.5 * sum of link max), the armor term only with the armor record and its component set.
//@WRITTEN 0x00465d78 ESDamage::packRegionDamageStates
UInt32 ESDamage::packRegionDamageStates() const
{
   UInt32 acc = 0;
   for( Int32 i = 0; i < regionVec.size(); i++ )
   {
      const Damage::Component *e = regionVec[ i ];
      UInt32 st;
      if( e->queued )
         st = 0;
      else
      {
         float cur = e->curHits, max = e->maxHits;
         const Damage::Configuration *a = e->armor;
         if( a && armorRecord && armorRecord->component )
         {
            cur = a->cur + cur;
            max = a->max + max;
         }
         const Int32 nLinks = e->attached.size();
         for( Int32 k = 0; k < nLinks; k++ )
         {
            const Damage::Configuration *l = e->attached[ k ];
            cur = l->cur * 0.5f + cur;
            max = l->max * 0.5f + max;
         }
         const float ratio = cur / max;
         if( !( ratio > 0.33f ) )      st = 1;
         else if( !( ratio > 0.66f ) ) st = 2;
         else                          st = 3;
      }
      acc = ( acc <<= 2 ) | st;
   }
   return acc;
}

//@ 0x00465e9c
bool ESDamage::allEntriesDestroyed() const
{
   for( Int32 i = 0; i < entryVec.size(); i++ )
      if( !entryVec[ i ]->queued )
         return false;
   return true;
}
