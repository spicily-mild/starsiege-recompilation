//
// ssVehicleParts.cpp -- the sub-objects the Vehicle constructor builds in place:
// the shield record, its blend range and inverted weight, the collision image, the position
// record, the blast alert timer and the nano repair record.
#include <ssSubsystemQueries.h> // the header static leads the module
#include <ssAngles.h>
#include <triggerCommand.h>
#include <simAction.h>
#include <ssSubsystemStateFlags.h>

// _ftol: Borland's __ftol truncates toward zero; the cast emits the same call.
static inline Int32 sFtol( long double v ) { return (Int32) v; }

// the reference-taking inline the compiler keeps as a pointer choice.
static inline const float &subsystemClampToLimit( const float &rate, const float &limit )
{
   return ( limit < rate ) ? limit : rate;
}

template<class T> inline const T &pickLesser( const T &a, const T &b )
{
   return ( a < b ) ? a : b;
}
#include <ssAreaDamage.h>
#include <ssProjectileDefinitionStore.h>






// The signed toggle: the byte is sign-extended and compared `< 1`, not `!= 0`. They agree on the
// 0/1 values the record holds; a byte of 0xff is -1 signed, so `< 1` is true and the flag becomes 1.
static inline UInt8 toggleSignedFlag( const UInt8 &v )
{
   return !(const bool &) v;       // the negation of a bool
}

static inline UInt8 toggleSignedFlag( const bool &v )     // the shield record's enabled byte is a bool
{
   return !v;
}


// The shield-record primitives.


// The shield record's optional quantised fields; the widths are arguments and a zero
// width means the field is absent.



static inline bool isNegative( float v ) { return v < 0.0f; }


// The inlined BitSet32 store every flag of the reader makes: (b ? m : 0) | (bits & ~m).
static inline void setFlagBit( UInt8 *v, Int32 off, UInt32 m, bool b )
{
   UInt32 *const p = (UInt32 *) ( v + off );
   *p = ( b ? m : 0 ) | ( *p & ~m );
}

// The inlined bool accessors the vehicle reader converts to a bool before it branches.
static inline Int32 byteBitI( const UInt8 *v, Int32 off, UInt8 m ) { return ( v[ off ] & m ) != 0; }
static inline bool byteBit( const UInt8 *v, Int32 off, UInt8 m ) { return ( v[ off ] & m ) != 0; }
static inline bool subsysOn( SSTurbineBoostRecord *rec )
{
   return rec->turbineBoostLevelOverDef() > 0.5f && rec->damageEntry->queued == 0;
}





extern "C" Int32              ss_component_hitpoints( Int32 key, float *outHits );

float ssSubsystemRecordSpawnLimit  ( const void *rec );

unsigned long gSsSbNullOps = 0;

VectorPtr<ShieldDefinition *> gSsShieldTypeRows;
VectorPtr<ShieldModulatorDefinition*> gSsModulatorRows;
VectorPtr<ShieldAmplifierDefinition*> gSsAmplifierRows;



// Constructs the shield record.  The final call to applyInvertedWeight( 0.0f ) leaves a fresh
// record with a valid blend.  Some slots are never written; the Vehicle is not zero-filled first.
//@WRITTEN 0x00466a08 SSShieldRecord::SSShieldRecord
SSShieldRecord::SSShieldRecord()
{
   // The two component slots are cleared by their own constructors (member construction, above).
   shieldComponent       = 0;

   enabled  = 1;
   switchedOn  = 1;

   strengthHigh    = 0;
   clampDirty = blendValid = dirty = 0;
   trackWanted = transitionAArmed = transitionBArmed = 0;

   // and, each stored twice by one load and two stores: chained assignments.
   transitionAStart = transitionBStart = -1.0f;
   transitionADelta = transitionBDelta = 0.0f;

   trackedObjectHolder      = 0;
   callbackSink        = 0;
   reducedAngle = 0.0f;
   strength     = 0.0f;
   damageEntry  = 0;
   lastRate          = 0.0f;

   // `push 0` -- one argument, and it is the float 0.0f, not an integer 0.
   applyInvertedWeight( 0.0f );
}

// Stores the dirty byte, then the raw angle, then reduces the angle modulo 2pi.  The raw angle is
// stored before the reduction and overwritten by it.
//@WRITTEN 0x00466a94 SSShieldRecord::setAngleWrapped
void SSShieldRecord::setAngleWrapped( float angle )
{
   SSShieldRecord *r = this;

   r->dirty = 1;
   r->reducedAngle = angle;

   // a -= trunc( a / 2pi ) * 2pi, expanded in place.
   const Int32 turns = (Int32) ( r->reducedAngle * 0.15915494309189535 );
   r->reducedAngle -= turns * SS_TWO_PI;
}

// setAngleWrapped( angle + delta ); the angle is read before the callee's dirty-byte store.
//@WRITTEN 0x00466adc SSShieldRecord::addAngleWrapped
void SSShieldRecord::addAngleWrapped( float delta )
{
   setAngleWrapped( reducedAngle + delta );
}

//@WRITTEN 0x00466af4 SSShieldRecord::getReducedAngle
float SSShieldRecord::getReducedAngle()
{
   return reducedAngle;
}

// nothing calls it directly. The record is marked dirty; a direction shorter than 0.1
// leaves a zero angle, any other is normalised and turned into the angle atan2( -x, y ), kept non-negative.
//@WRITTEN 0x00466af8 SSShieldRecord::setFacingFromVector
void SSShieldRecord::setFacingFromVector( const Point2F &direction )
{
   dirty = 1;
   float lenSq = ( direction.x * direction.x ) + ( direction.y * direction.y );
   if( lenSq < 0.01f )
      reducedAngle   = 0.0f;
   else
   {
      Point2F flat = direction;
      flat *= m_invsqrtf( lenSq );
      reducedAngle = m_atan( flat.y, -flat.x );
      if( reducedAngle < 0.0f )
         reducedAngle = SS_TWO_PI_F + reducedAngle;
   }
}

// The pair { sin(-a), cos(-a) }: the sine and cosine of the negated arc angle.
//@WRITTEN 0x00466bc4 SSShieldRecord::cosSinOfNegatedAngle
void SSShieldRecord::cosSinOfNegatedAngle( Point2F *out )
{
   m_sincos( reducedAngle, &out->x, &out->y );
   out->x = -1.0f * out->x;
}

// min( 1, ( strength + 0.4 ) / maxStrength ), or zero when there is no shield definition, its
// queued component is set, or the strength is exactly zero.  The scale is not guarded against zero.
//@WRITTEN 0x00466bf0 SSShieldRecord::fraction
float SSShieldRecord::fraction() const
{
   if( !shieldComponent
       || ( damageEntry && damageEntry->queued ) )
      return 0.0f;

   if( strength == 0.0f )
      return 0.0f;

   const float one = 1.0f;
   const float ratio = ( strength + 0.4f )
      / shieldComponent->spawnLimit;
   return pickLesser( one, ratio );
}

//@WRITTEN 0x00466c68 SSShieldRecord::getSubsystemRateIfPresent
float SSShieldRecord::getSubsystemRateIfPresent()
{
   if( !shieldComponent )
      return 0.0f;

   if( !damageEntry )
      return 1.0f;

   return damageEntry->curHits * invMaxHits * shieldComponent->spawnLimit;
}

void SSShieldRecord::recordClampToLimit( float limit )
{
   clampDirty = 1;

   strength =
      subsystemClampToLimit( getSubsystemRateIfPresent(), limit );
}

// Sets the record's blend range and precomputes its scale, 4 / ( ( 1 - lo ) * ( 1 + hi ) ).  The
// arguments are (hi, lo).
void SSShieldRecord::setBlendRange( float hi, float lo )
{
   blendValid = 1;

   blendHigh  = hi;
   blendLow   = lo;

   // the denominator in x87 and divides unconditionally.
   // Do not round it through a float local or replace zero-denominator results.
   blendScale = 4.0f / ( ( 1.0f - blendLow ) * ( 1.0f + blendHigh ) );
}

// the range back.  Nothing in the image calls it.
//@ 0x00466d08
void SSShieldRecord::getBlendRange( float *hi, float *lo ) const
{
   *hi = blendHigh;
   *lo = blendLow;
}

//@WRITTEN 0x00466d18 SSShieldRecord::clampIndexToCount
void SSShieldRecord::clampIndexToCount( Int32 index, Int32 count )
{
   if( index >= count )
      index = count - 1;
   if( index < 0 )
      index = 0;
   applyInvertedWeight( (float) index / (float) ( count - 1 ) );
}

//@WRITTEN 0x00466d50 SSShieldRecord::recQuantize
Int32 SSShieldRecord::recQuantize( Int32 range )
{
   float t = 1.0f - blendHigh;
   return sFtol( (long double) ( range - 1 ) * t + 0.05f );
}

//@WRITTEN 0x00466d88 shieldClampScaledIndexToCount
static void shieldClampScaledIndexToCount( UInt8 *rec, Int32 delta, Int32 count )
{
   ( (SSShieldRecord *) rec )->clampIndexToCount( ( (SSShieldRecord *) rec )->recQuantize( count ) + delta, count );
}

// applies a 0..1 weight to the shield record, inverted. It supplies the fixed low end
// -1.0f (an immediate, this function's own) and 1.0f - weight as the high end, so a larger weight
// makes a smaller range. clampIndexToCount passes index / ( count - 1 );
// advanceAndApplyClampedWeight passes a value clamped to [0.0f, 1.0f].
void SSShieldRecord::applyInvertedWeight( float weight )
{
   float inverted = 1.0f - weight;
   setBlendRange( inverted, -1.0f );
}

//@WRITTEN 0x00466dd4 SSShieldRecord::getCurrentWeight
float SSShieldRecord::getCurrentWeight()
{
   return 1.0f - blendHigh;
}

// adds delta to the current weight, clamps it to [0.0f, 1.0f] and applies it through
// SSShieldRecord::applyInvertedWeight. The lower clamp is `!( w >= 0.0f )` so that a NaN weight becomes 0.0f.
//@WRITTEN 0x00466de4 SSShieldRecord::advanceClampedWeight
void SSShieldRecord::advanceClampedWeight( float delta )
{
   delta = getCurrentWeight() + delta;

   if( !( delta >= 0.0f ) )
      delta = 0.0f;
   else if( delta > 1.0f )
      delta = 1.0f;

   applyInvertedWeight( delta );
}

//@ 0x00466e38
float SSShieldRecord::absorbDamageInArc( const SimDamageEvent *event, const RMat3F *toLocal )
{
   clampDirty = 1;

   if( !shieldModulator.typeRow )
      return absorbDamage( event, 1.0f );

   RMat3F m = *toLocal;
   m.inverse();

   Point3F d;
   m_mul( event->mv, m, &d );

   Point2F flat;
   flat = d;
   float lenSq = ( flat.x * flat.x ) + ( flat.y * flat.y );

   if( lenSq < SS_HIT_ARC_MIN_LEN_SQ )
      return absorbDamage( event, 1.0f );

   flat *= m_invsqrtf( lenSq );

   Point2F pair;
   cosSinOfNegatedAngle( &pair );
   float a = -m_asm_dot2( &flat, &pair );

   if( a < blendLow )
      return event->damageValue;

   a = ( a - blendLow ) / ( 1.0f - blendLow );
   float factor = ( ( 1.0f - a ) * blendHigh ) + a;
   return absorbDamage( event, factor );
}

//@WRITTEN 0x00467184 SSShieldRecord::absorbDamage
float SSShieldRecord::absorbDamage( const SimDamageEvent *event, float factor )
{
   if( !shieldComponent || ( damageEntry && damageEntry->queued != 0 ) )
      return event->damageValue;

   // surface count.  Writing `*(float*)&level` here would read the same dword as a denormal.
   float level = (float) event->collisionInfo->surfaces.size();
   float dmg   = event->damageValue;

   // a compare with 0.0f and an x87 not-equal branch, so an unordered compare -- a NaN
   // level takes the substitution.  It guards the divide at the very end of the function.
   if( level == 0.0f )
      level = 1.0f;

   dmg = level * dmg;

   float acc = 0.0f;

   // The order is blendScale * strength * factor, all three multiplied before the call at
   // disturb st0.
   float budget = blendScale * strength * factor;

   float rate = shieldAmplifier.amplifierFactor() * ( (const ShieldDefinition *) shieldComponent )->efficiency;

   if( shieldModulator.typeRow )
   {
      // The first term is (1 - d) and the second (1 + d).
      float d    = ( blendScale - 1.0f ) * ( (const ShieldDefinition *) shieldModulator.typeRow )->capacity;
      float lerp = ( ( 1.0f - d ) * ( 1.0f - factor ) ) + ( ( 1.0f + d ) * factor );
      rate = lerp * rate;
   }

   // The floor is applied when the test is NOT above-or-equal -- which includes a NaN.
   // Written as the negated `>=` for that reason.
   if( !( rate >= SS_SUBSYS_MIN_RATE ) )
      rate = SS_SUBSYS_MIN_RATE;

   budget = rate * budget;

   if( event->projectileId > 0 )
   {
      const SSProjectileDefinitionRecord *def = findProjectileDefinitionRecord( event->projectileId );
      float share = dmg * def->impactChannels[ 4 ];
      dmg -= share;
      acc = share + acc;
      dmg = def->impactChannels[ 6 ] * dmg;

      if( dmg > budget )
      {
         float over = dmg - budget;

         // the SAME 0.01f the rate floor uses, here as a divisor guard on a
         // Different quantity.  One constant, two jobs.
         if( def->impactChannels[ 6 ] > SS_SUBSYS_MIN_RATE )
            over /= def->impactChannels[ 6 ];

         acc = over + acc;
         dmg = budget;
      }
   }
   else
   {
      if( event->damageType == 1 )
      {
         // See the header: this is NOT M4's 75/25 applier split.
         acc = dmg * SS_SUBSYS_SPLIT_ACC;
         dmg = dmg * SS_SUBSYS_SPLIT_KEEP;
      }

      // The same clamp as the other arm, without the divisor step.
      if( dmg > budget )
      {
         acc = ( dmg - budget ) + acc;
         dmg = budget;
      }
   }

   // dmg / ( blendScale * rate ), and the divisor is the scaled rate rather than the raw one.
   strength = strength - ( dmg / ( blendScale * rate ) );

   // Integer zero store, which is 0.0f and not -0.0f.
   if( !( strength >= 0.0f ) )
      strength   = 0.0f;

   acc /= level;
   return acc;
}

// Stores the sink and the source.  The reactor sink is the first argument.
//@WRITTEN 0x00467364 SSShieldRecord::setSinkAndSource
void SSShieldRecord::setSinkAndSource( Reactor *sink, SimObject **source )
{
   callbackSink = sink;
   trackedObjectHolder = source;
}

//@WRITTEN 0x0046736c SSShieldRecord::setEnabled
void SSShieldRecord::setEnabled( bool newState )
{
   if( newState != enabled )
   {
      keepEnabled = 1;
      enabled = newState;

      Reactor *sink = callbackSink;
      if( sink && shieldComponent )
      {
         if( enabled )
         {
            // addCallbackEntry( sink, &strength, &keepEnabled,
            //                                           cap = rate, rate = component->rechargeRate )
            sink->addCallbackEntry( &strength, &keepEnabled,
                                getSubsystemRateIfPresent(), shieldComponent->rechargeRate );
            strengthHigh = 0;
         }
         else
            callbackSink->removeCallbackEntry( &strength );
      }
   }
}

//@WRITTEN 0x004673c8 SSShieldRecord::updateEnableState
void SSShieldRecord::updateEnableState( const TMat3F *ownerTransform, float dt )
{
   const SSShieldComponent *entry = shieldComponent;
   const Damage::Component *comp;

   if( entry == 0 || ( damageEntry != 0 && damageEntry->queued != 0 ) )
      {
      if( enabled )
         setEnabled( false );
      return;
      }

   // Arm 2: the off-then-on pair.
   comp = damageEntry;
   if( comp != 0 && comp->curHits != lastRate )
      {
      setEnabled( false );
      setEnabled( true );
      // An integer dword move: the bit pattern is copied, not round-tripped through x87.
      lastRate = damageEntry->curHits;
      }

   // Arm 3: face the tracked object.
   if( !( !trackingActive || !trackedObjectHolder || !*trackedObjectHolder ) )
      {
         Point3F v = ( (SimMovement *) *trackedObjectHolder )->transform.p;
         v -= ownerTransform->p;

         Point3F out;
         RMat3F m = *ownerTransform;

         m.inverse();

         m_Point3F_RMat3F_mul( &v, &m, &out );

         // only X and Y survive into the call, as a two-float pair.
         setFacingFromVector( Point2F( out.x, out.y ) );
      }

   // Arm 4: decay the level, then two independent tail tests.
   if( enabled == 0 )
      {
      if( strength > 0.0f && dt > 1e-5f )
         {
         const SSShieldComponent *e = shieldComponent;
         strength = strength - ( e->spawnLimit * dt / e->decayDivisor );

         // an integer zero, not a float store of 0.0f.  Same bits, kept as written.
         if( strength < 0.0f )
            strength   = 0.0f;
         }
      }

   // The flag is set when 0.15 * defB4 is below the level, i.e. when the level is high.
   if( 0.15f * shieldComponent->spawnLimit < strength )
      strengthHigh = 1;

   // Enabled but not dirty -> switch off.
   if( enabled != 0 && keepEnabled == 0 )
      setEnabled( false );
}

// The dispatcher: a local event is applied now, any other is queued.  Neither callee returns
// anything this function propagates.
//@WRITTEN 0x004676fc SSShieldRecord::dispatchSubsystemToggleOrRelease
void SSShieldRecord::dispatchSubsystemToggleOrRelease( const SimActionEvent *ev, bool local )
{
   if( local )
      handleSubsystemToggleEvent( ev );
   else
      applySubsystemReleaseCommand( ev );
}

//@WRITTEN 0x0046770c SSShieldRecord::applySubsystemReleaseCommand
void SSShieldRecord::applySubsystemReleaseCommand( const SimActionEvent *ev )
{
   void *const shieldBound = shieldComponent;
   if( !shieldBound )
      return;

   // The plain on/off is exempt; the other five need the modulator.
   const Int32 action = ev->action;
   if( action != IDACTION_SHIELD && !shieldModulator.typeRow )
      return;

   switch( action )
   {
      // Shield -- toggle the wanted on/off byte.  This is the byte, and the ONLY
      // byte, whose 0->1 edge makes ssTriggerCommand.cpp play IDSFX_SHIELD_ON.
      case IDACTION_SHIELD:
         switchedOn = !switchedOn;
         break;

      case IDACTION_SHIELD + 1:
         trackWanted = !trackWanted;
         transitionBArmed = 0;
         transitionBStart = -1.0f;
         transitionBDelta = 0.0f;
         break;

      // Shield+2 -- arm transition A and accumulate the sample into its delta.
      case IDACTION_SHIELD + 2:
         transitionAArmed = 1;
         transitionADelta += ev->fValue;
         break;

      // Shield+3 -- arm transition A, clear its delta, SET its start.
      case IDACTION_SHIELD + 3:
         transitionAArmed = 1;
         transitionADelta = 0.0f;
         transitionAStart = ev->fValue;
         break;

      // Shield+4 -- the same shape on transition B; also clears the wanted tracking byte.
      case IDACTION_SHIELD + 4:
         trackWanted = 0;
         transitionBArmed = 1;
         transitionBDelta += ev->fValue;
         break;

      // SHIELD_ROTATION_SET.
      case IDACTION_SHIELD_ROTATION_SET:
         trackWanted = 0;
         transitionBArmed = 1;
         transitionBDelta = 0.0f;
         transitionBStart = ev->fValue;
         break;
   }
}

// The apply half: every arm writes state the vehicle uses now.  Nothing here touches the four
// replicated want bytes; that is the queue half's job (applySubsystemReleaseCommand).
//@WRITTEN 0x004677cc SSShieldRecord::handleSubsystemToggleEvent
void SSShieldRecord::handleSubsystemToggleEvent( const SimActionEvent *ev )
{
   if( !shieldComponent )
      return;

   // The plain on/off is exempt; the other five need the modulator.
   const Int32 action = ev->action;
   if( action != IDACTION_SHIELD && !shieldModulator.typeRow )
      return;

   switch( action )
   {
      // SHIELD: the toggled effective state, through setEnabled.
      case IDACTION_SHIELD:
         setEnabled( !enabled );
         break;

      case IDACTION_SHIELD + 1:
         {
         const UInt8 toggled = toggleSignedFlag( trackingActive );

         setTrackingIfHeld( toggled );
         }
         break;

      // Shield+2 -- advance the blend weight by the sample and clamp.
      case IDACTION_SHIELD + 2:
         advanceClampedWeight( ev->fValue );
         break;

      // Shield+3 -- set the blend weight to the sample, not clamped: this arm calls
      // and only the arm above routes through the clamp.
      case IDACTION_SHIELD + 3:
         applyInvertedWeight( ev->fValue );
         break;

      case IDACTION_SHIELD + 4:
         addAngleWrapped( (float) ( SS_TWO_PI * ev->fValue ) );
         break;

      case IDACTION_SHIELD_ROTATION_SET:
         setAngleWrapped( (float) ( SS_TWO_PI * ev->fValue ) );
         break;
   }
}

//@WRITTEN 0x0046788c SSShieldRecord::packOptionalQuantizedFields
void SSShieldRecord::packOptionalQuantizedFields( BitStream *bs, Int32 wA, Int32 wC, Int32 wB )
{
   // The width test is part of the enabled test, as the reader SSShieldRecord::unpackOptionalQuantizedFieldsToShield writes it.
   if( bs->writeFlag( enabled != 0 && shieldComponent != 0 ) && ( wA != 0 || wB != 0 ) )
   {
      bs->writeFlag( (bool &) trackingActive );
      if( wA != 0 )
         if( bs->writeFlag( (bool &) blendValid ) )
            bs->writeInt( recQuantize( 1 << wA ), wA );
      if( wB != 0 )
         if( bs->writeFlag( (bool &) dirty ) )
            bs->writeInt( (Int32) ( getReducedAngle() * ( 1.0L / ( 2.0L * M_PI ) ) *
                              (long double) ( 1 << wB ) + 0.01f ), wB );
   }
   if( wC != 0 )
      if( bs->writeFlag( clampDirty != 0 && shieldComponent != 0 ) )
         bs->writeInt( (Int32) ( (long double) strength / shieldComponent->spawnLimit *
                           (long double) ( ( 1 << wC ) - 1 ) ), wC );
   clampDirty = 0;
   blendValid = 0;
   dirty = 0;
}

//@WRITTEN 0x004679cc SSShieldRecord::unpackOptionalQuantizedFieldsToShield
void SSShieldRecord::unpackOptionalQuantizedFieldsToShield( BitStream *bs,
                                                      Int32 wA, Int32 wC, Int32 wB )
{
   bool enabled = bs->readFlag();
   setEnabled( enabled );
   if( enabled && ( wA != 0 || wB != 0 ) )
   {
      UInt8 wasTracking = trackingActive;
      bool tracking = bs->readFlag();
      setTrackingIfHeld( tracking );
      if( wA != 0 && bs->readFlag() )
         clampIndexToCount( bs->readInt( wA ), 1 << wA );
      if( wB != 0 && bs->readFlag() )
      {
         float angle = bs->readInt( wB ) * ( 2.0 * M_PI ) / ( 1 << wB );
         if( !tracking || !wasTracking )
            setAngleWrapped( angle );
      }
   }
   if( wC != 0 && bs->readFlag() )
   {
      float fraction = (float) bs->readInt( wC ) / ( ( 1 << wC ) - 1 );
      if( shieldComponent )
         recordClampToLimit( shieldComponent->spawnLimit * fraction );
   }
}

// Fills the flag buffer from the shield record and consumes the record's two latches.
//@WRITTEN 0x00467c14 SSShieldRecord::packSubsystemStateFlags
void SSShieldRecord::packSubsystemStateFlags( SSPvsFlagBuf *buf, Int32 bits1, Int32 unused, Int32 bits2 )
{
   buf->b[ 0 ] = switchedOn;
   buf->b[ 1 ] = trackWanted;
   buf->b[ 2 ] = transitionAArmed && bits1 != 0;
   buf->b[ 3 ] = transitionBArmed && bits2 != 0;
   if( bits1 != 0 && buf->b[ 2 ] != 0 )
   {
      buf->b[ 4 ] = isNegative( transitionAStart );
      if( buf->b[ 4 ] != 0 )
      {
         buf->v8 = (Int32) ( (float) ( 1L << bits1 ) * transitionADelta );
         buf->v8 += 1L << ( bits1 - 1 );
      }
      else
         buf->v8 = (Int32) ( ( transitionAStart + transitionADelta ) * (float) ( 1L << bits1 ) );
      if( buf->v8 < 0 )
         buf->v8 = 0;
      else if( ( 1L << bits1 ) - 1 < buf->v8 )
         buf->v8 = ( 1L << bits1 ) - 1;
      transitionAArmed = false;
      transitionAStart = -1.0f;
      transitionADelta = 0.0f;
   }
   if( bits2 != 0 && buf->b[ 3 ] != 0 )
   {
      buf->b[ 5 ] = isNegative( transitionBStart );
      if( buf->b[ 5 ] != 0 )
         buf->vC = (Int32) ( (float) ( 1L << bits2 ) * transitionBDelta + 0.01f );
      else
         buf->vC = (Int32) ( ( transitionBStart + transitionBDelta ) * (float) ( 1L << bits2 ) + 0.01f );
      transitionBArmed = false;
      transitionBStart = -1.0f;
      transitionBDelta = 0.0f;
   }
}

// The shield record's half of the flag bytes, the inverse of packSubsystemStateFlags.
//@WRITTEN 0x00467d94 SSShieldRecord::applySubsystemStateFlags
void SSShieldRecord::applySubsystemStateFlags( const SSPvsFlagBuf *buf, Int32 bits1, Int32 unused, Int32 bits2 )
{
   setEnabled( buf->b[ 0 ] );
   if( shieldModulator.typeRow == 0 )
      return;
   if( shieldModulator.scaledLevel() < 0.5f )
      return;
   if( enabled != 0 )
      setTrackingIfHeld( buf->b[ 1 ] );
   else
      setTrackingIfHeld( 0 );
   if( bits1 != 0 && buf->b[ 2 ] != 0 && enabled != 0 )
   {
      if( buf->b[ 4 ] != 0 )
         shieldClampScaledIndexToCount( (UInt8 *) this, buf->v8 - ( 1L << ( bits1 - 1 ) ), 1L << bits1 );
      else
         clampIndexToCount( buf->v8, 1L << bits1 );
   }
   if( bits2 != 0 && buf->b[ 3 ] != 0 && enabled != 0 )
   {
      // The angle is formed inside each arm, not once.
      if( buf->b[ 5 ] != 0 )
         addAngleWrapped( (float) ( (double) buf->vC * SS_TWO_PI
                                               / (double) ( 1L << bits2 ) ) );
      else
         setAngleWrapped( (float) ( (double) buf->vC * SS_TWO_PI
                                               / (double) ( 1L << bits2 ) ) );
   }
}

//@WRITTEN 0x00467ee4 SSPvsFlagBuf::packSubsystemStateFlags
void SSPvsFlagBuf::packSubsystemStateFlags( BitStream *bs, Int32 bits1, Int32 unused, Int32 bits2 ) const
{
   bs->writeFlag( ((const bool *) b)[ 0 ] );
   bs->writeFlag( ((const bool *) b)[ 1 ] );
   if( bits1 != 0 )
      if( bs->writeFlag( ((const bool *) b)[ 2 ] ) )
      {
         bs->writeFlag( ((const bool *) b)[ 4 ] );
         bs->writeInt( v8, bits1 );
      }
   if( bits2 != 0 )
      if( bs->writeFlag( ((const bool *) b)[ 3 ] ) )
      {
         bs->writeFlag( ((const bool *) b)[ 5 ] );
         bs->writeInt( vC, bits2 );
      }
}

//@WRITTEN 0x00467f60 SSPvsFlagBuf::unpackSubsystemStateFlags
void SSPvsFlagBuf::unpackSubsystemStateFlags( BitStream *bs, Int32 bits1, Int32 unused, Int32 bits2 )
{
   b[ 0 ] = bs->readFlag();
   b[ 1 ] = bs->readFlag();
   if( bits1 != 0 )
   {
      if( ( b[ 2 ] = bs->readFlag() ) != 0 )
      {
         b[ 4 ] = bs->readFlag();
         v8 = bs->readInt( bits1 );
      }
   }
   if( bits2 != 0 )
   {
      if( ( b[ 3 ] = bs->readFlag() ) != 0 )
      {
         b[ 5 ] = bs->readFlag();
         vC = bs->readInt( bits2 );
      }
   }
}

//@WRITTEN 0x00468108 SSShieldRecord::bindShield
void SSShieldRecord::bindShield( Int32 key, Damage::Component *entry )
{
   shieldComponent = 0;
   damageEntry = 0;
   invMaxHits = 0;
   for( Int32 i = 0; i < gSsShieldTypeRows.size(); i++ )
      if( key == gSsShieldTypeRows[ i ]->id )
      {
         shieldComponent = (SSShieldComponent *) gSsShieldTypeRows[ i ];
         damageEntry = entry;
         if( damageEntry && damageEntry->maxHits > 0.0f )
            invMaxHits = 1.0f / damageEntry->maxHits;
      }
   enabled = 0;
   if( callbackSink )
      callbackSink->removeCallbackEntry( &strength );
}

// 140 bytes: the shield registry's find-or-create.  First match by id returns; otherwise a 0xc4-byte row is
// constructed in line and appended.
//@WRITTEN 0x0046818c shieldFindOrCreate
ShieldDefinition *shieldFindOrCreate( Int32 key )
{
   for( int i = 0; i < gSsShieldTypeRows.size(); i++ )
      if( key == gSsShieldTypeRows[ i ]->id )
         return gSsShieldTypeRows[ i ];

   ShieldDefinition *row = new ShieldDefinition;
   gSsShieldTypeRows.push_back( row );
   return row;
}

//@WRITTEN 0x00468218 SSShieldAttachment::bindModulator
void SSShieldAttachment::bindModulator( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   Int32 i;
   for( i = 0; i < gSsModulatorRows.size(); i++ )
      if( key == gSsModulatorRows[ i ]->id )
         break;
   if( i != gSsModulatorRows.size() )
   {
      typeRow = gSsModulatorRows[ i ];
      damageEntry = entry;
      if( damageEntry && damageEntry->maxHits > 0.0f )
         invMaxHits = 1.0f / damageEntry->maxHits;
   }
}

// the twin of findOrCreateBatteryTypeRow over with a 0xb8-byte row.
//@WRITTEN 0x0046828c findOrCreateModulatorTypeRow
ShieldModulatorDefinition *findOrCreateModulatorTypeRow( Int32 key )
{
   for( int i = 0; i < gSsModulatorRows.size(); i++ )
      if( key == gSsModulatorRows[ i ]->id )
         return gSsModulatorRows[ i ];
   ShieldModulatorDefinition *row = new ShieldModulatorDefinition;
   gSsModulatorRows.push_back( row );
   return row;
}

// the amplifier's gain.  A null row returns (1.0f) and reads nothing else; a null entry supplies 0.0f for the
// health fraction, and the (gain - 1) term is still applied to it.
//@WRITTEN 0x00468318 SSShieldAttachment::amplifierFactor
float SSShieldAttachment::amplifierFactor() const
{
   if( !typeRow )
      return 1.0f;

   return scaledLevel() * ( ( (const ShieldAmplifierDefinition *) typeRow )->defB4 - 1.0f ) + 1.0f;
}

//@WRITTEN 0x0046835c SSShieldAttachment::bindAmplifier
void SSShieldAttachment::bindAmplifier( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   Int32 i;
   for( i = 0; i < gSsAmplifierRows.size(); i++ )
      if( key == gSsAmplifierRows[ i ]->id )
         break;
   if( i != gSsAmplifierRows.size() )
   {
      typeRow = gSsAmplifierRows[ i ];
      damageEntry = entry;
      if( damageEntry && damageEntry->maxHits > 0.0f )
         invMaxHits = 1.0f / damageEntry->maxHits;
   }
}

// the twin of findOrCreateBatteryTypeRow over with a 0xb8-byte row.
//@WRITTEN 0x004683d0 findOrCreateAmplifierTypeRow
ShieldAmplifierDefinition *findOrCreateAmplifierTypeRow( Int32 key )
{
   for( int i = 0; i < gSsAmplifierRows.size(); i++ )
      if( key == gSsAmplifierRows[ i ]->id )
         return gSsAmplifierRows[ i ];
   ShieldAmplifierDefinition *row = new ShieldAmplifierDefinition;
   gSsAmplifierRows.push_back( row );
   return row;
}

