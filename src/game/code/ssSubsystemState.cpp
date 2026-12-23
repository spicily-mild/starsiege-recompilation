//
// ssSubsystemState.cpp -- the power/reactor state block the original Vehicle carries, and
// the 0x0054fxxx cluster that operates on it.  Transcribed from Starsiege.exe.
//
//    ssInitSubsystemStateBlock    76 bytes
//    Reactor::levelFraction    92 bytes
//    Reactor::setLevelClamped    67 bytes
//    Reactor::consumeFailureTickIfDue    62 bytes
//    ssSubsystemCapacity    44 bytes
//    isSubsystemUsable   548 bytes
//    Reactor::addCallbackEntry   127 bytes
//    Reactor::removeCallbackEntry   103 bytes
//    ssSubsystemTickerReset    14 bytes
//    ssSubsystemTickerSet    29 bytes
//    ssSubsystemTickerClear    10 bytes
//    ssSubsystemTickerUpdate    70 bytes
//
// The capacity accessor returns a float on the x87 stack and the tick divides by it.
// Reactor::levelFraction scales nothing: it returns the record's level, or 0.0f when there is
// no reactor or the capacity is degenerate.
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <string.h>
#include <new.h>

#include <stdlib.h>

#include <simBase.h>
#include <ssDamage.h>
#include <ssSubsystemState.h>

static void bindBatteryTypeRow( const BatteryDefinition **slot, Int32 key );


// Reactor::Reactor. The ticker's and the drain vector's (block size 5) constructors
// are the member constructors and run before this body. invMaxHits and two pad bytes are not
// written: only the reactor binder sets invMaxHits, together with the component it is read under.
//@WRITTEN 0x0054f248 Reactor::Reactor
Reactor::Reactor()
{
   type = 0;
   level = 0.0f;
   component = 0;
   destroyedAnnounced = 0;
   rechargeEnabled = 0;

   ticker.set( 15.0f, false, 0.0f );
}


// Reactor::levelFraction: the level, or 0.0f with no reactor or a degenerate
// capacity. It recomputes the capacity inline rather than calling capacity().
//@WRITTEN 0x0054f294 Reactor::levelFraction
float Reactor::levelFraction() const
{
   const ReactorDefinition *t;
   if( ( t = type ) == 0 )
      return 0.0f;

   const BatteryDefinition * const &b = battery.row;
   if( IsZero( ( b ? b->capacity : 0.0f ) + t->baseCapacity ) )
      return 0.0f;

   return level;
}


// Reactor::setLevelClamped: level = clamp( value, 0, 1 ), written with BC5
// <stdlib.h>'s reference templates, whose frame temporaries and compare senses are the original ones.
//@WRITTEN 0x0054f2f8 Reactor::setLevelClamped
void Reactor::setLevelClamped( float value )
{
   level = max( 0.0f, min( 1.0f, value ) );
}


// Reactor::consumeFailureTickIfDue: pops one queued failure tick. The queue advances
// whether or not the caller acts on the result; it is a signed shift, so a pending value that
// reached the sign bit does not stay set.
bool Reactor::consumeFailureTickIfDue()
{
   if( !rechargeEnabled )
      return false;

   // The cast is DeltaTimer'this own inline `operator bool()`: it shifts the queue and answers the
   // old bit 0.
   if( level < 0.25f && (bool) ticker )
   {
      ticker.reset();
      return true;
   }
   return false;
}


// Reactor::capacity: the reactor's base capacity plus the battery's. The battery is
// read through a reference, which makes bcc32 compare in memory instead of loading and testing.
//@WRITTEN 0x0054f380 ssSubsystemCapacity
float Reactor::capacity() const
{
   if( type )
   {
      const BatteryDefinition * const &b = battery.row;
      return type->baseCapacity                     // (the test's load, read again)
             + ( b ? b->capacity : 0.0f );
   }
   return 0.0f;
}


// Reactor::bindBatteryBlock: `level` is a fraction of the capacity and binding a battery
// changes the capacity, so the absolute charge is taken first and re-expressed against the new
// capacity afterwards. There is no lower clamp: a negative charge stays negative.
//@WRITTEN 0x0054f3b0 Reactor::bindBatteryBlock
void Reactor::bindBatteryBlock( Int32 key )
{
   float charge = capacity() * level;

   bindBatteryTypeRow( &battery.row, key );

   if( IsZero( capacity() ) )
      level = 0.0f;
   else
   {
      level = charge / capacity();
      if( level > 1.0f )
         level = 1.0f;
   }
}

// isSubsystemUsable: the per-tick charge and spend pass, the only consumer of
// the drain list. It answers whether the stored charge changed materially this tick (the caller
// sets a ghost dirty bit from it). The parameter is a `void *` because the declaring header and
// its caller already spell it so, and the mangled name depends on it.
//@WRITTEN 0x0054f42c isSubsystemUsable
bool isSubsystemUsable( void *ctx, float delta )
{
   Reactor *s = (Reactor *) ctx;
   float                  scale;         // declared first, so the first frame slot

   // No reactor, or a component that is installed and destroyed. A record with no component passes.
   if( !s->type || ( s->component && s->component->queued ) )
   {
      s->rechargeEnabled = 0;
      return false;
   }

   // The result is discarded; Reactor::consumeFailureTickIfDue reads the queue. This call is the only
   // thing that advances it.
   s->ticker.update( delta );

   // The charge, in absolute units.
   float avail = s->capacity() * s->level;

   if( s->rechargeEnabled )
   {
      // curHits / maxHits of the reactor's damage entry.
      float boost;
      if( s->component )
         boost = s->component->curHits * s->invMaxHits;
      else
         boost = 0.0f;                        // an integer store of the bits

      avail += s->type->outputRate * delta * 0.5f * ( 1.0f + boost );
   }

   // The whole distribution is skipped on an empty list: with no drains the tick is charge-only
   // and `avail` still gets renormalised below.
   if( s->drains.size() )
   {
      Vector<Reactor::Consumer>::iterator e;

      // Pass 1: total demand. end() is recomputed every pass.
      float demand = 0.0f;
      for( e = s->drains.begin(); e != s->drains.end(); e++ )
      {
         // A cap of 0.0f means uncapped; the compare is Borland's `==`, true when unordered.
         if( e->cap == 0.0f )
            demand += e->rate * delta;
         else if( *e->level < e->cap )
            // BC5 <stdlib.h>'s min( room, want ): both operands are frame temporaries.
            demand += min( e->cap - *e->level, e->rate * delta );
      }

      // The ration. There is no guard on demand == 0: it cannot be reached, because demand >
      // avail with demand zero would need a negative avail.
      bool  ok;                                  // cl
      if( demand > avail )
      {
         scale = avail / demand;
         ok    = false;
      }
      else
      {
         scale = 1.0f;
         ok    = true;
      }

      // Pass 2: spend.
      for( e = s->drains.begin(); e != s->drains.end(); e++ )
      {
         // The same admission test as pass 1.
         if( e->cap == 0.0f || *e->level < e->cap )
         {
            float amt = e->rate * delta * scale;

            // Only a capped drain gets trimmed, against the level as it is now, so an earlier
            // drain in the same pass can change it.
            if( e->cap != 0.0f && amt + *e->level > e->cap )
               amt = e->cap - *e->level;

            avail     -= amt;
            *e->level += amt;

            if( e->satisfied )
               *e->satisfied = ok;
         }
      }
   }

   // Back to a fraction. There is no zero guard: a zero capacity divides to an infinity, and a
   // guard would change a value the ghost writer packs.
   avail /= s->capacity();

   // The same two-step clamp as Reactor::setLevelClamped.
   avail = max( 0.0f, min( 1.0f, avail ) );

   // types.h's IsEqual( new, old ), inverted: the stored charge changed this tick.
   bool changed = !IsEqual( avail, s->level );
   s->level = avail;
   return changed;
}


// Reactor::addCallbackEntry: upsert of a drain entry keyed by its level pointer; the
// entry is 16 bytes, copied as four dwords.
void Reactor::addCallbackEntry( float *level, UInt8 *satisfied,
                         float cap, float rate )
{
   Reactor::Consumer entry;
   entry.cap       = cap;
   entry.rate      = rate;
   entry.level     = level;
   entry.satisfied = satisfied;

   for( Vector<Reactor::Consumer>::iterator e = drains.begin(); e != drains.end(); e++ )
   {
      if( e->level == level )
      {
         *e = entry;
         return;
      }
   }

   drains.push_back( entry );
}


// Reactor::removeCallbackEntry: erase by key. It returns after the first match; a
// duplicate key cannot exist, because the only way in is the upsert above.
void Reactor::removeCallbackEntry( float *level )
{
   for( Vector<Reactor::Consumer>::iterator e = drains.begin(); e != drains.end(); e++ )
   {
      if( e->level == level )
      {
         drains.erase( e );
         return;
      }
   }
}


// Reactor::totalDrainRate: the sum of the drain rates; nothing in the image
// calls it.
//@WRITTEN 0x0054f748 Reactor::totalDrainRate
float Reactor::totalDrainRate() const
{
   float sum = 0.0f;
   for( Vector<Reactor::Consumer>::const_iterator e = drains.begin(); e != drains.end(); e++ )
      sum += e->rate;
   return sum;
}


// The reactor and battery type registries.
VectorPtr<ReactorDefinition *> gSsReactorTypeRows;
VectorPtr<BatteryDefinition *> gSsBatteryTypeRows;

// Reactor::packChargeLevelIfFlagged: the writer of the codec below. One flag, then
// the level as a 7-bit sample. The GhostManager is never read.
//@WRITTEN 0x0054f778 Reactor::packChargeLevelIfFlagged
UInt32 Reactor::packChargeLevelIfFlagged( Net::GhostManager *gm, UInt32 mask, BitStream *bs )
{
   if( bs->writeFlag( ( mask & 0x40 ) != 0 ) )   // Vehicle::NetMaskReactorCharge (this unit does not see Vehicle)
   {
      float fraction = levelFraction();
      bs->writeInt( (Int32) ( fraction * 126.0f + 0.5f ), 7 );
   }
   return 0;
}

// Reactor::unpackOptionalIntField: the reader. One optional 7-bit sample, blended
// into the level at 70/30. The GhostManager and `create` are never read; they are the original
// signature's. The scale goes through a one-line inline because bcc32 keeps an inline's by-value
// parameter in a register, where a plain local used once is propagated away; the original
// helper's name is not known.
static inline float levelFromWireInt( Int32 raw ) { return (float) raw / 126.0f; }

//@WRITTEN 0x0054f7d4 Reactor::unpackOptionalIntField
void Reactor::unpackOptionalIntField( Net::GhostManager *gm, BitStream *bs, bool create )
{
   if( bs->readFlag() )
   {
      float sample = levelFromWireInt( bs->readInt( 7 ) );
      sample = min( 1.0f, max( 0.0f, sample ) );
      level = level * 0.7f + sample * 0.3f;
   }
}

//@WRITTEN 0x0054f8a8 Reactor::bindReactorEntry
void Reactor::bindReactorEntry( Int32 key, const Damage::Component *entryArg )
{
   type = 0;
   component = 0;
   invMaxHits = 0;
   for( Int32 i = 0; i < gSsReactorTypeRows.size(); i++ )
      if( key == gSsReactorTypeRows[ i ]->id )
      {
         type = gSsReactorTypeRows[ i ];
         component = entryArg;
         if( component && component->maxHits > 0.0f )
            invMaxHits = 1.0f / component->maxHits;
      }
}


// findOrCreateReactorTypeRow: newReactor's find-or-create. The first match by id
// returns; otherwise a row is constructed in line and appended.
//@WRITTEN 0x0054f91c findOrCreateReactorTypeRow
ReactorDefinition *findOrCreateReactorTypeRow( Int32 key )
{
   for( int i = 0; i < gSsReactorTypeRows.size(); i++ )
      if( key == gSsReactorTypeRows[ i ]->id )
         return gSsReactorTypeRows[ i ];

   ReactorDefinition *row = new ReactorDefinition;
   gSsReactorTypeRows.push_back( row );
   return row;
}

// bindBatteryTypeRow: the first match by id, else null.
//@WRITTEN 0x0054f9a8 bindBatteryTypeRow
static void bindBatteryTypeRow( const BatteryDefinition **slot, Int32 key )
{
   for( int i = 0; i < gSsBatteryTypeRows.size(); i++ )
      if( key == gSsBatteryTypeRows[ i ]->id )
      {
         *slot = gSsBatteryTypeRows[ i ];
         return;
      }
   *slot = 0;
}

// findOrCreateBatteryTypeRow: newBattery's find-or-create, the twin of the
// reactor's.
//@WRITTEN 0x0054f9e4 findOrCreateBatteryTypeRow
BatteryDefinition *findOrCreateBatteryTypeRow( Int32 key )
{
   for( int i = 0; i < gSsBatteryTypeRows.size(); i++ )
      if( key == gSsBatteryTypeRows[ i ]->id )
         return gSsBatteryTypeRows[ i ];

   BatteryDefinition *row = new BatteryDefinition;
   gSsBatteryTypeRows.push_back( row );
   return row;
}


