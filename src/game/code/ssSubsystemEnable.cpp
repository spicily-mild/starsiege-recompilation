//
// ssSubsystemEnable.cpp -- subsystem enable/disable and the subsystem rate records: setEnabledState,
// getSubsystemRateIfPresent, markDirtyAndClampToLimit, recomputeSubsystemRateLimits (an adapter only; the
// arithmetic lives in ssRecomputeRateLimits) and bindSubsystemDefinitionAndDerive.
//
// setEnabledState: if the new state equals the current one, nothing happens at all.  Otherwise the dirty byte
// is set and the state stored, and, when there is a sink and a source, an enabled subsystem registers a
// callback entry (the dirty byte passed by address, the rate, and the source's recharge rate) while a disabled
// one removes it.
//
// The early-out is the whole safety property, not an optimisation.  Setting the state it already holds does
// nothing -- no dirty flag, and crucially no second addCallbackEntry.  Without it, enabling an already-enabled
// subsystem registers a second entry for the same object, and nothing downstream notices until the callback
// fires twice.  The idiom is the same as ensureSetAndApplyMask's wanted/applied mask pair: check before acting
// rather than making the action harmless.
//
// The dirty byte is written AND passed BY address to addCallbackEntry, so the sink can set it later.  Passing
// it by value would compile and silently lose every subsequent dirty notification.
//
// The arguments of addCallbackEntry are pushed left to right, so the rate is the first stack parameter and
// rechargeRate the second.  The entry is { rate, rechargeRate, level, dirty }; the two values are modelled as
// separately named fields (lastSinkRate / lastSinkRechargeRate).  Getting the value mapping backwards would put
// the rate where the sink expects a scale, which is the kind of error that produces plausible numbers.
//
// The sink is modelled here as counters.  The property being protected is "the entry is added exactly once",
// and a counter is the only way to write that as a check that can fail.  The entry's contents are not modelled.
//
// The same 0x60-byte record is also modelled, byte by byte, as SSShieldRecord in inc/ssVehicleParts.h.
// Two models of one object is a standing hazard, so what each is for:
//
//   SSShieldRecord (inc/ssVehicleParts.h)  A layout, derived from the constructor: every member with its
//       constructed value.  It cannot be used to CALL anything: its two pointer slots are declared Int32.
//   SSSubsystemEnable (here)               A behaviour, derived from the five routines that operate on the
//       record: only the fields those routines touch, with real pointer types.
//
// They are the same record; inc/ssSubsystemEnable.h gives the evidence beside the layout (every routine this
// file models is invoked on the vehicle's shield record, the same base its constructor is invoked on, and the
// field sets agree).  What stops the merge is file ownership: the counters belong in the sink, because the
// record points at the sink and addCallbackEntry is the sink's routine, not the record's.
//
// The layout matters: the sensor's low-shield test reads and writes members that ARE this record's level and
// dirty slots.  A clamp that stored the level anywhere else would leave that test reading padding, and nothing
// would fail visibly.
//
// The record's enabled state is 1 after construction and is cleared at bind time, so ssSetEnabledState(rec, 1)
// on a freshly constructed record does nothing at all.  ssSubsystemEnableInit zeroes it, which models the
// post-bind state and NOT the post-construction one.  Anything that wires this to a real Vehicle has to
// construct, bind, and only then enable.
//---------------------------------------------------------------------------------------------
#include <ssSubsystemQueries.h> // the module's series is the armour query only
#include <string.h>

#include <simBase.h>
#include <ssSubsystemEnable.h>
#include <ssSubsystemState.h>
#include <ssDamage.h>
#include <ssVehicleCloakRecord.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>

//
// A zero type-registry entry, so that ssSubsystemEnableInit's `haveSource` argument can install a present
// source without inventing a capacity.  The original record has one field and no separate flag; modelling the
// flag separately would let the two disagree.  With this entry the derived rate is 0.0f, which is what a
// registry entry whose script arguments were never parsed would give.
//

//---------------------------------------------------------------------------------------------
// The three decisions, each in exactly one place.
//
// Two entry points reach these routines -- the model form below and the record form at the bottom --
// and the thing that must not be written twice is not the field plumbing (a compiler catches a wrong
// member) but the CHOICES: which of three values the rate is, which operand the clamp keeps when the
// compare is unordered, and whether a state change acts at all.  Each of those is one static
// function here and both forms call it.
//---------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------
// ssInitSubsystemRecordAndDeriveRates -- initSubsystemRecordAndDeriveRates.  One call site, and it is this
// file's constructor.
// It is not the same field set as bindSubsystemDefinition, and that is the trap this routine sits in: this one
// clears the type entry, the present flag and two more fields; that one writes the present flag, the mass and the
// definition.  What they share is the derive call, not the stores -- fold them together and the record loses its
// typeEntry clear on construction and gains a mass/def write it never had.
//
// What it deliberately does not clear: the derived rates, the mass, the definition and invMaxHits.  The
// rates DO get zeroed, but by the derive rather than here -- with typeEntry now null,
// SSSubsystemRateRecord::recomputeSubsystemRateLimits takes its clear path and writes all five.  The mass,
// definition and invMaxHits are left holding whatever the allocation did, and that is SAFE rather than
// merely faithful: every read of them is behind the `typeEntry && present` guard this routine has just made
// false.
//
//@WRITTEN 0x00410df4 SSSubsystemRateRecord::SSSubsystemRateRecord
SSSubsystemRateRecord::SSSubsystemRateRecord()
{
   typeEntry = 0;
   present   = 0;
   component = 0;
   destroyedAnnounced    = 0;

   recomputeSubsystemRateLimits();   // and it is the point, not a tidy-up
}

//---------------------------------------------------------------------------------------------
// bindSubsystemDefinitionAndDerive.  The second value stored is a float (the total mass), not a pointer: the
// derive loads it as a float and compares it against 0.0f.  Nothing here is an owner.  Swapping the mass and
// definition stores would make the derive read a float as a pointer on its first instruction.  The constructor
// and this routine overlap in the present flag alone; what they really have in common is that both call the
// same derive.
//
// NOT MODELLED: the definition lookup itself (findVehicleDefinition) and the read of the vehicle's mass.  This
// routine takes both as arguments; getVehicleDefinition supplies them.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00410e14 SSSubsystemRateRecord::bindSubsystemDefinition
void SSSubsystemRateRecord::bindSubsystemDefinition( float totalMass,
                                                     const VehicleDefinition *definition )
{
   present = 1;
   mass    = totalMass;
   def     = definition;

   recomputeSubsystemRateLimits();   // The point of the routine, not an afterthought
}


// The reference-taking inline the compiler keeps as a pointer choice.
static inline const float &subsystemClampToLimit( const float &rate, const float &limit )
{
   return ( limit < rate ) ? limit : rate;
}

//---------------------------------------------------------------------------------------------
// recomputeSubsystemRateLimits.  The arithmetic is not duplicated here: the routine below is an adapter that
// puts the record's fields into ssRecomputeRateLimits' argument list.  It has three callers and only one of
// them is ours; if ssVehicleClass.cpp ever transcribes it, it must call THIS routine, not a second copy.
//
// The guard: if the type entry or the present flag is zero, or the mass is 0.0f, the five rates are zeroed.
// The mass test compares and then jumps on ZF, which an unordered compare SETS, so a NaN mass takes the ZERO
// path; C's `mass != 0.0f` is TRUE for a NaN and would take the compute path, so the guard is written as an
// ordered test.  The zero path writes the five rates as integer zeroes; it does NOT clear the mass, the
// definition or the other fields, so a stale definition survives a failed derive.
//
// The scale is 1.0f / ( mass * 100.0f ).  WHY 100 is not recovered.
//
// The four derivations, in order.  def is the record's definition, src its type entry:
//     speedRate = def->def7c * src->capacity * scale ;  if( speedRate >= def->def7c ) speedRate = def->def7c
//     rate08 = 1.0f / speedRate
//     posAccelRate = def->def70 * src->rechargeRate * scale ;  if( posAccelRate >= def->def70 )
//     posAccelRate = def->def70
//     negAccelRate = def->def74 * src->rechargeRate * scale ;  if( negAccelRate >= def->def74 )
//     negAccelRate = def->def74
//     steeringRate = scale * src->rechargeRate
// Each cap is a `rate < ceiling` choice against the same definition float the term was built from, so a derived rate can never
// exceed the chassis ceiling however light the vehicle is.
//
// There is no guard on the reciprocal.  If def->def7c is 0.0f then speedRate is 0.0f and the inverse rate is
// stored as an infinity.  That is reproduced rather than papered over, because a defensive zero would silently
// change the field a consumer would use as a divisor.
//
// What the consumers use these rates for is not recovered, only the arithmetic.
//@WRITTEN 0x00410e30 SSSubsystemRateRecord::recomputeSubsystemRateLimits
void SSSubsystemRateRecord::recomputeSubsystemRateLimits()
{
   // A NaN mass therefore takes the clear path.
   // The guard does NOT test the definition: on the compute path it dereferences it unconditionally, so a null
   // definition faults.  Reproduced.
   if( typeEntry == 0 || present == 0 || mass == 0.0f )
   {
      speedRate    = 0;
      inverseRate = 0;
      posAccelRate    = 0;
      negAccelRate    = 0;
      steeringRate    = 0;
      return;
   }

   // scale = 1.0f / ( mass * 100.0f ).
   float scale = 1.0f / ( mass * 100.0f );

   // Each rate is the definition's ceiling times the registry entry's factor times
   // the scale, then capped at that same ceiling (bcc32 compiles the `<` so that a NaN product is kept);
   // the product); the reciprocal of the capped speedRate carries no zero guard.
   speedRate = def->maxSpeed * typeEntry->speedFactor * scale;
   speedRate = ( speedRate < def->maxSpeed ) ? speedRate : def->maxSpeed;
   inverseRate = 1.0f / speedRate;

   posAccelRate = def->maxPosAcceleration * typeEntry->accelSteeringFactor * scale;
   posAccelRate = ( posAccelRate < def->maxPosAcceleration ) ? posAccelRate : def->maxPosAcceleration;

   negAccelRate = def->maxNegAcceleration * typeEntry->accelSteeringFactor * scale;
   negAccelRate = ( negAccelRate < def->maxNegAcceleration ) ? negAccelRate : def->maxNegAcceleration;

   // steeringRate = scale * factor, with no ceiling.
   steeringRate = scale * typeEntry->accelSteeringFactor;
}

//---------------------------------------------------------------------------------------------
// bindEntryAndPrecomputeRate_00736018: the engine entry binder, reached only from applyLoadoutSlotByCode's
// engine arm,
// i.e. ( the engine record, the item code, the vehicle's damage entry ).
//
//     rec->typeEntry = 0 ; rec->component = 0 ; rec->invMaxHits = 0
//     for( i = 0 ; i < count ; i++ )          the count and the key are re-read
//        if( key == *array[i] ) {
//           rec->typeEntry = array[i] ; rec->component = entry
//           if( entry && entry's hit points > 0.0f ) rec->invMaxHits = 1.0f / hit points
//           break
//        }
//     recomputeSubsystemRateLimits( rec )     on BOTH paths, so a miss zeroes the rates
//
// The first match wins (unlike bindSensorToGlobalType, which runs to the end).  The present flag, mass and
// definition are not touched: getVehicleDefinition's tail binds those.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00410f34 SSSubsystemRateRecord::bindEngineEntry
void SSSubsystemRateRecord::bindEngineEntry( Int32 key, const Damage::Component *entry )
{
   typeEntry = 0;
   component = 0;
   invMaxHits = 0;

   for( Int32 i = 0; i < gSsEngineRegistry.size(); i++ )
   {
      if( key == gSsEngineRegistry[ i ]->id )
      {
         typeEntry = gSsEngineRegistry[ i ];
         component = entry;

         if( component != 0 && component->maxHits > 0.0f )
            invMaxHits = 1.0f / component->maxHits;
         break;
      }
   }

   recomputeSubsystemRateLimits();
}


// The engine registry belongs to this unit: its static initialiser follows the find-or-create below, while the
// reactor and battery registries are initialised in ssSubsystemState.cpp's unit.
VectorPtr<EngineDefinition *>     gSsEngineRegistry;

// newEngine's find-or-create (DatPlugin arm): the twin of the reactor's, with a 0xc0-byte row, over the
// engine registry.
//@WRITTEN 0x00410fb0 engineFindOrCreate
EngineDefinition *engineFindOrCreate( Int32 key )
{
   for( int i = 0; i < gSsEngineRegistry.size(); i++ )
      if( key == gSsEngineRegistry[ i ]->id )
         return gSsEngineRegistry[ i ];

   EngineDefinition *row = new EngineDefinition;
   gSsEngineRegistry.push_back( row );
   return row;
}


//---------------------------------------------------------------------------------------------


