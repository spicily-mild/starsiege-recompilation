#include <grdFile.h>              // the pool opens .dtb .dtf .sae
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

#include <flyer.h>
#include <simGame.h>
#include <weaponArray.h>
#include <ssFlyerInit.h>
#include <netGhostManager.h>

static inline float flAngle( Int32 n )
{
   return (float)( (double)( (long double)n / 65534.0L ) * SS_TWO_PI - M_PI );
}

inline float Flyer::dequantiseAim( Int32 n ) const
{
   return (float) ( (long double) n * ( 1.0L / 1022.0L ) * 2.0f * aimLimits.x - aimLimits.x );
}

static inline float flDequantiseAngle( Int32 n )
{
   return (float) ( (double) ( (long double) n * ( 1.0L / 65534.0L ) ) * 6.28318530717958647692 - M_PI );
}
#define FL_WRITE_ANGLE16( bs, theta )                                                                      \
   {                                                                                                       \
      float t = (float) ( ( (double) ( theta ) + M_PI ) * ( 1.0L / ( 2.0L * M_PI ) ) );                           \
      ( bs )->writeInt( (Int32) ( ( t > 1.0f ? t - (float) (Int32) t                                       \
                                  : t < -1.0f ? t - (float) ( (Int32) t - 1 )                              \
                                  : t ) * 65534.0f + 0.5f ), 16 );                                         \
   }
#include <ssOnAddInit.h>
#include <flyerNetWrite.h>

static inline bool flyerTaskFlag( const Flyer *flyer )
{
   return flyer->taskController->stamps.taskType == SSAiTaskOwner::AiTaskNone ? false : true;
}
#include <vehicleRenderImage.h>
class Vehicle;
#define SSFM_NO_GROUND_BITS       0x46fa0000UL   // 32000.0f, stored as an integer move
#include "FearPlayerPSC.h"
#include <ssMissionLoco.h>
#include <ssRandomScale.h>
void clearGlobalObjectVector( void );
inline void Vehicle::setOwnerPsc( PlayerPacketStreamClient *psc ) { ownerPsc = psc; psc->ssSetControlObject( this ); }
SSComponent *findRegistryEntryByKey( Int32 key );
const char  *describeLoadoutItemTag( UInt32 typeBit );


//=================================================================================================
// 1,328 B -- replicateMovementAt60Hz: a
// delta detector, gated at 0.0167 s -- not 1/60 -- by the flyer's own clock.  Quantises the live
// state, compares each group against the shadow of what was last sent and raises the ghost mask bits
// for the groups that moved.  Called from spawnIntoWorld and the tick
//
//   gate:   objectClock - repl.replicateStamp < 0.0167f  -> return, nothing written; else the stamp is
//           moved as a DWORD;
//   repl.txTime = ftol( clock * 256 )  (the unshadowed time);
//   angles: EulerF::set( the world transform ) -> three 16-bit angles into repl.txAngles[0..2], and the
//           three floats of the angular velocity (aVelocity) into repl.txAngles[3..5], each
//           (rad + pi) * (1/2pi) rounded to float32, wrapped to (-1, 1), * 65534 + 0.5, truncated;
//           if either triple differs from its shadow (repl.sentAngles[0..2] / [3..5]): mask |= 0x1000 and
//           ALL SIX shadows are rewritten;
//   position: detectPositionChange( positionRecord, publishedTransform.p, &first, &second ): first -> 0x400, and
//           only then second -> 0x800 (nested);
//   velocity: lVelocity as (v + 64) * 32 truncated into repl.txVelocity; if the triple differs from
//           repl.sentVelocity: mask |= 0x2000 and the shadows are rewritten;
//   setMaskBits( mask ) -- unconditionally once the gate passes, mask 0 included.
//=================================================================================================

#define FL_QUANTISE_ANGLE16( dst, radians ) \
   { \
      float t = (float) ( ( (radians) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) ); \
      (dst) = (Int32) ( ( t > 1.0f ? t - (Int32) t \
                                   : t < -1.0f ? t - ( (Int32) t - 1 ) \
                                               : t ) * 65534.0f + 0.5f ); \
   }

//@WRITTEN 0x00441838 Flyer::replicateMovementAt60Hz
void Flyer::replicateMovementAt60Hz()
{
   if( objectClock - repl.replicateStamp < 0.0167f )
      return;

   repl.replicateStamp = objectClock;
   UInt32 mask = 0;

   repl.txTime = (Int32) ( objectClock * 256.0f );

   EulerF euler;
   euler.set( publishedTransform );
   FL_QUANTISE_ANGLE16( repl.txAngle.x, euler.x );
   FL_QUANTISE_ANGLE16( repl.txAngle.y, euler.y );
   FL_QUANTISE_ANGLE16( repl.txAngle.z, euler.z );

   const float *av = &aVelocity.x;
   FL_QUANTISE_ANGLE16( repl.txRate.x, av[ 0 ] );
   FL_QUANTISE_ANGLE16( repl.txRate.y, av[ 1 ] );
   FL_QUANTISE_ANGLE16( repl.txRate.z, av[ 2 ] );

   if( repl.txAngle != repl.sentAngle
       || repl.txRate != repl.sentRate )
   {
      repl.sentAngle = repl.txAngle;
      repl.sentRate = repl.txRate;
      mask |= NetMaskHeadingAngle;
   }

   {
      bool changed, second;
      positionRecord.detectChange( publishedTransform.p, &changed, &second );
      if( changed )
      {
         mask |= NetMaskPosition;
         if( second )
            mask |= NetMaskPositionReset;
      }
   }

   repl.txVelocity.x = (Int32) ( ( lVelocity.x + 64.0f ) * 32.0f );
   repl.txVelocity.y = (Int32) ( ( lVelocity.y + 64.0f ) * 32.0f );
   repl.txVelocity.z = (Int32) ( ( lVelocity.z + 64.0f ) * 32.0f );

   if( repl.txVelocity != repl.sentVelocity )
   {
      repl.sentVelocity = repl.txVelocity;
      mask |= NetMaskVelocity;
   }

   setMaskBits( mask );
}


//=================================================================================================
// -- updateMovementNavigation.  The navigation state (nav.state) picks the update:
//     0: updateGroundNavigationState;
//     1: the destination (nav.effective) is first set to the flyer's own position (transform's
//        position), then updateGroundNavigationState;
//     2: selectGaitFromGroundSlope;  any other state does nothing here.
// Then the three navigation outputs nav.axisX / axisY / axisZ are clamped to [-1, 1], and each gets a
// random jitter subtracted:   out -= ( R * 2^-32 * ( noise - 0 ) + 0 ) + 0.5 * noise
// with noise = pitchNoise / rollNoise / yawNoise and R the next word of the game generator.
//=================================================================================================
static inline float flClampUnit( float v )
{
   return !( v < 1.0f ) ? 1.0f : !( v > -1.0f ) ? -1.0f : v;
}

// The jitter, one copy per axis: the noise is copied to a local (the by-value parameter of the original
// inline), the span is that local minus 0.0f, and the word is read as an unsigned 32-bit value (zero-extended to 64 bits), scaled by
// 2^-32 as a float, then by the span; the subtraction from the axis happens at extended precision and is rounded ONCE, by the final float store.
// The half-noise term and the axis itself are read straight from the object.
#define FL_NAV_JITTER( axis, noiseMember )                                                                     \
   {                                                                                                           \
      float noise = ( noiseMember );                                                                           \
      float span = noise - 0.0f;                                                                               \
      ( axis ) = (float) ( (long double) ( axis )                                                              \
                           - ( ( (long double) (UInt32) ssGameRandom.getInt() * SS_RANDOM_UNIT_F * span + 0.0f ) \
                               + 0.5f * ( noiseMember ) ) );                                                   \
   }




class SSFlRunTimer
{
public:
   Timer timer;
   bool  running;

   void   start();
   double elapsed() const;
};

//@WRITTEN 0x00441d68 Flyer::packUpdate
DWORD Flyer::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs )
{
   const DWORD retained = Vehicle::packUpdate( gm, mask, bs );

   if( ( mask & NetMaskInitial ) && testGhostBit( FlyerPackOwnerLayout ) )
   {
      bs->writeInt( repl.txAngle.x, 16 );
      bs->writeInt( repl.txAngle.y, 16 );
      bs->writeInt( repl.txAngle.z, 16 );
   }
   if( testGhostBit( FlyerPackOwnerLayout ) )
   {
      bs->writeFlag( flyerTaskFlag( this ) );
      bs->writeFlag( orientationGate );
      if( flyerTaskFlag( this ) || orientationGate )
      {
         if( bs->writeFlag( ( mask & NetMaskHeadingAngle ) != 0 ) )
         {
            bs->writeInt( repl.txAngle.x, 16 );
            bs->writeInt( repl.txAngle.y, 16 );
            bs->writeInt( repl.txAngle.z, 16 );
            bs->writeInt( repl.txRate.x, 16 );
            bs->writeInt( repl.txRate.y, 16 );
            bs->writeInt( repl.txRate.z, 16 );
         }
      }
      if( bs->writeFlag( testGhostBit( SS_VEHICLE_STATE_AIM_DRIVEN ) ) )
      {
         if( bs->writeFlag( ( mask & NetMaskRangePair ) != 0 ) )
         {
            bs->writeInt( repl.txScaled[0], 5 );
            bs->writeInt( repl.txScaled[1], 5 );
         }
      }
   }
   else
   {
      if( bs->writeFlag( ( mask & NetMaskRangePair ) != 0 ) )
      {
         bs->writeInt( repl.txScaled[0], 5 );
         bs->writeInt( repl.txScaled[1], 5 );
      }
      if( bs->writeFlag( ( mask & NetMaskHeadingAngle ) != 0 ) )
      {
         bs->writeInt( repl.txAngle.x, 16 );
         bs->writeInt( repl.txAngle.y, 16 );
         bs->writeInt( repl.txAngle.z, 16 );
         bs->writeInt( repl.txRate.x, 16 );
         bs->writeInt( repl.txRate.y, 16 );
         bs->writeInt( repl.txRate.z, 16 );
      }
   }
   if( bs->writeFlag( ( mask & NetMaskPosition ) != 0 ) )
      positionRecord.packPosition( bs, ( mask & ( NetMaskInitial | NetMaskPositionReset ) ) != 0 );
   if( bs->writeFlag( ( mask & NetMaskVelocity ) != 0 ) )
   {
      bs->writeInt( repl.txVelocity.x, 12 );
      bs->writeInt( repl.txVelocity.y, 12 );
      bs->writeInt( repl.txVelocity.z, 12 );
   }
   bs->writeInt( repl.txTime, 10 );
   bs->writeInt( destructionState, 2 );
   bs->writeFlag( soundOn );
   vehicleStateFlags &= ~(UInt32) FlyerPackRecipientOwns;
   vehicleStateFlags &= ~(UInt32) FlyerPackOwnerLayout;
   return retained;
}

// The reader of packUpdate above: the two agree operation for operation, width for width, gate for
// gate (36 operations).  Parent::unpackUpdate first; then, with no ghost manager, the three 16-bit
// angles when the vehicle is locally owned; otherwise the flag/int groups packUpdate writes, the
// position (unpackQuantizedPosition against packPosition), three 12-bit velocities, the 10-bit time,
// the 2-bit destruction state and the sound flag.
// The reader gates on isLocallyOwned() where the writer tests ghost bit FlyerPackOwnerLayout: one
// predicate, a different bit of the same word on each side.  The received block (rx*) and the sent block (tx*) correspond term
// for term except that only the received one holds the position.
// The 10-bit time is a clock modulo 4 seconds, unwrapped against the previous absolute time; a
// position more than 200 units from the current one (40000, compared squared) snaps the vehicle.
// readFlag is expanded inline; on overrun it sets the stream's error byte and does not advance.
//@ 0x004420bc
void Flyer::unpackUpdate( Net::GhostManager *gm, BitStream *bs )
{
   rxAgeTimer.reset();
   Parent::unpackUpdate( gm, bs );
   if( Net::getLastError()[0] )     // stable build: Vehicle refused the create (unknown definition): the rest is not read
      return;
#line 264
   if( manager == 0 )
   {
      if( isLocallyOwned() )
      {
         rxAngles.x = flAngle( bs->readInt( 16 ) );
         rxAngles.y = flAngle( bs->readInt( 16 ) );
         rxAngles.z = flAngle( bs->readInt( 16 ) );
         netFlags.set( PolledGhost );
         commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED );
      }
      positionRecord.terrain = (SimTerrain *)gm->getManager()->findObject( SimTerrainId );
   }
   if( isLocallyOwned() )
   {
      if( demoRecordingActive ) recordDemoState();
      inputGate = bs->readFlag();
      orientationGate = bs->readFlag();
      if( inputGate || orientationGate )
      {
         if( bs->readFlag() )
         {
            rxAngles.x = flAngle( bs->readInt( 16 ) );
            rxAngles.y = flAngle( bs->readInt( 16 ) );
            rxAngles.z = flAngle( bs->readInt( 16 ) );
            rxAngleRates.x = flAngle( bs->readInt( 16 ) );
            rxAngleRates.y = flAngle( bs->readInt( 16 ) );
            rxAngleRates.z = flAngle( bs->readInt( 16 ) );
         }
      }
      vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, bs->readFlag() );
      if( vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) && bs->readFlag() )
      {
         rxScaled[0] = decodeAimPitch( bs->readInt( 5 ) );
         rxScaled[1] = decodeAimYaw( bs->readInt( 5 ) );
      }
   }
   else
   {
      if( bs->readFlag() )
      {
         rxScaled[0] = decodeAimPitch( bs->readInt( 5 ) );
         rxScaled[1] = decodeAimYaw( bs->readInt( 5 ) );
      }
      if( bs->readFlag() ) {
         rxAngles.x = flAngle( bs->readInt( 16 ) );
         rxAngles.y = flAngle( bs->readInt( 16 ) );
         rxAngles.z = flAngle( bs->readInt( 16 ) );
         rxAngleRates.x = flAngle( bs->readInt( 16 ) );
         rxAngleRates.y = flAngle( bs->readInt( 16 ) );
         rxAngleRates.z = flAngle( bs->readInt( 16 ) );
      }
   }
   if( bs->readFlag() )
   {
      positionRecord.unpack( bs );
      rxPosition = positionRecord.position;
   }
   if( bs->readFlag() )
   {
      rxVelocity.x = (float)bs->readInt( 12 ) * 0.03125f - 64.0f;
      rxVelocity.y = (float)bs->readInt( 12 ) * 0.03125f - 64.0f;
      rxVelocity.z = (float)bs->readInt( 12 ) * 0.03125f - 64.0f;
   }
   bool warp = false;
   if( manager != 0 )
   {
      Point3F delta = rxPosition - publishedTransform.p;
      if( m_dot( delta, delta ) > 40000.0f || gSSEditEventState )
         warp = true;
   }
   rxTime = (float)bs->readInt( 10 ) * SS_SNAPSHOT_TIME_STEP;
   if( manager == 0 || warp ) rxTimeLast = rxTime;
   else
   {
      Int32 whole = (Int32)rxTimeLast;
      float frac = rxTimeLast - (float)whole;
      Int32 remainder = whole % 4;
      if( (float)remainder + frac > rxTime )
         rxTime = (float)( whole / 4 + 1 ) * 4.0f + rxTime;
      else
         rxTime = (float)( whole / 4 ) * 4.0f + rxTime;
   }
   rxTimeValid = 1;
   if( manager == 0 )
   {
      TMat3F xf( rxAngles, rxPosition );
      processEvent( &SimObjectTransformEvent( xf ) );
   }
   if( warp )
   {
      publishedTransform.p = rxPosition;
      SimMovement::setTransform( publishedTransform );
   }
   destructionState = bs->readInt( 2 );
   bool wasOn = soundOn;
   soundOn = bs->readFlag();
   if( vehicleDefinition && soundOn != wasOn )
   {
      setActiveLoopingSound( soundOn ? ( (FlyerDefinition *)vehicleDefinition )->startupSound : ( (FlyerDefinition *)vehicleDefinition )->shutdownSound );
   }
   if( !vehicleDefinition ) soundOn = 0;
}

//@WRITTEN 0x00442ba8 Flyer::packVehicleState
void Flyer::packVehicleState( BitStream *bs )
{
   // Idiom 5B: op 11's predicate is computed HERE, before the base call, and held across it.
   register bool sendRawPosition = weaponArray->fireRequestMask != 0;

   Vehicle::packVehicleState( bs );

   // op 1 -- the delta gate.  Bit 4 of the ghost bits skips the whole group, and the cache is NOT touched on that arm.
   if( testVehicleStateFlag( 0x10 ) )
   {
      bs->writeFlag( false );
   }
   else
   {
      Point2I q;
      q.x = (Int32) ( ( ( aimAngles.x + aimLimits.x ) / ( 2.0f * aimLimits.x ) ) * 1022.0f + 0.5f );
      q.y = (Int32) ( ( ( aimAngles.y + aimLimits.y ) / ( 2.0f * aimLimits.y ) ) * 1022.0f + 0.5f );

      // The comparison is on the quantised integers, so a float change smaller than one step does not re-send.
      if( bs->writeFlag( ( q.x != quantState.lastSentPair.x ) || ( q.y != quantState.lastSentPair.y ) ) )
      {
         quantState.lastSentPair = q;

         bs->writeInt( q.x, 10 );
         bs->writeInt( q.y, 10 );
      }
   }

   // op 4 -- the angle gate; the flag is the negation of orientationGate.
   if( bs->writeFlag( !orientationGate ) )
   {
      EulerF euler;
      euler.set( publishedTransform );

      FL_WRITE_ANGLE16( bs, euler.x )
      FL_WRITE_ANGLE16( bs, euler.y )
      FL_WRITE_ANGLE16( bs, euler.z )

      // ops 8..10 -- three object floats (aVelocity), through the same quantiser.
      FL_WRITE_ANGLE16( bs, aVelocity.x )
      FL_WRITE_ANGLE16( bs, aVelocity.y )
      FL_WRITE_ANGLE16( bs, aVelocity.z )
   }

   // op 11 -- THE RAW-POSITION GATE, on the predicate hoisted above the base call.  ops 12..14 -- three FOUR-BYTE writes of
   // the transform's position, unquantised, each from a stack copy whose address the stream receives.
   if( bs->writeFlag( sendRawPosition ) )
   {
      float t0 = publishedTransform.p.x;
      bs->write( 4, &t0 );

      float t1 = publishedTransform.p.y;
      bs->write( 4, &t1 );

      float t2 = publishedTransform.p.z;
      bs->write( 4, &t2 );
   }
}

//@WRITTEN 0x00443090 Flyer::unpackVehicleState
void Flyer::unpackVehicleState( BitStream *bs )
{
   float  savedAngleC;
   Point3F spin;
   TMat3F savedXform;
   EulerF rot;

   if( orientationGate )
   {
      savedXform = publishedTransform;
      savedAngleC = aVelocity.z;
   }

   Vehicle::unpackVehicleState( bs );

   // ops 1..3 -- THE 10-BIT PAIR.
   if( bs->readFlag() )
   {
      aimAngles.x = dequantiseAim( bs->readInt( 10 ) );

      aimAngles.y = dequantiseAim( bs->readInt( 10 ) );

      setMaskBits( NetMaskRangePair );
   }

   // ops 4..10 -- THE SIX 16-BIT angles.  The first three go to the matrix builder, the last three land in the object.  BOTH
   // groups are decoded before either is applied, and if orientationGate is set neither is applied.
   if( bs->readFlag() )
   {
      rot.x  = flDequantiseAngle( bs->readInt( 16 ) );
      rot.y  = flDequantiseAngle( bs->readInt( 16 ) );
      rot.z  = flDequantiseAngle( bs->readInt( 16 ) );
      spin.x = flDequantiseAngle( bs->readInt( 16 ) );
      spin.y = flDequantiseAngle( bs->readInt( 16 ) );
      spin.z = flDequantiseAngle( bs->readInt( 16 ) );

      if( orientationGate == 0 )
      {
         setPosition( TMat3F( rot, publishedTransform.p ), true );

         // ops 8..10 land after the transform call.
         aVelocity.x = spin.x;
         aVelocity.y = spin.y;
         aVelocity.z = spin.z;
      }
   }

   // The restore arm: a separate `if` on a third read of the byte, not an `else`.
   if( orientationGate )
   {
      aVelocity.z = savedAngleC;
      setPosition( savedXform, true );
   }

   // ops 11..14 -- the raw position.  The 13-dword copy fills the received transform from the local one and the three 4-byte
   // reads then overwrite its position field.
   if( !bs->readFlag() )
      return;

   rxTransform = getTransform();

   float *dest;
   dest = &rxTransform.p.x;  bs->read( 4, dest );
   dest = &rxTransform.p.y;  bs->read( 4, dest );
   dest = &rxTransform.p.z;  bs->read( 4, dest );
}

IMPLEMENT_PERSISTENT_TAGS( Flyer, FOURCC( 'F', 'L', 'Y', 'R' ), 0x112 );

// Original data order: the pod codes, then the control codes (adjacent, so a pod index
// past the fourth reads on into the control codes), read by Flyer::spawnIntoWorld.
extern const Int32 flPodCodes[ 4 ] = { 0x2a, 0x2c, 0x2b, 0x2d };
extern const Int32 flCtlCodes[ 4 ] = { 0x2e, 0x30, 0x2f, 0x31 };

// Herc::read's twin (Tank::read is the third): the stream is wrapped in an LZH decompressor,
// Vehicle::read runs over the wrapper, one more byte is switched on with no case, the wrapper is
// detached, the vehicle definition is looked up, then the caller's stream status is returned.
//@WRITTEN 0x00443440 Flyer::read
Persistent::Base::Error Flyer::read( StreamIO &sio, int version, int user )
{
   LZHRStream lzh( sio );

   const Persistent::Base::Error err = Vehicle::read( lzh, version, user );
   if( err )
      return err;

   UInt8 b;
   ( (StreamIO *) &lzh )->read( 1, &b );
   switch( b )
   {
      case 1:
         break;
   }
   lzh.detach();

   getVehicleDefinition();

   return ( sio.getStatus() == STRM_OK ) ? Persistent::Base::Ok
                                         : Persistent::Base::ReadError;
}

//@WRITTEN 0x004434d4 Flyer::write
Persistent::Base::Error Flyer::write( StreamIO &sio, int version, int user )
{
   LZHWStream lzh( sio );
   const Persistent::Base::Error err = Vehicle::write( lzh, version, user );
   if( err )
      return err;

   UInt8 b = 1;
   ( (StreamIO *) &lzh )->write( 1, &b );
   lzh.detach();
   return sio.getStatus() == STRM_OK ? Persistent::Base::Ok : Persistent::Base::WriteError;
}

//@WRITTEN 0x00443560 Flyer::loadShape
void Flyer::loadShape( Int32 key )
{
   definitionId = key;
   vehicleDefinition = findFlyerDefinition( definitionId );

   ResourceManager *rm = SimResource::get( manager );
   shapeHandle = rm->load( definition()->shapeName, true );
   esShapeInstance = new ESShapeInstance( shapeHandle, *rm );
   if( clientRenderImage )
      clientRenderImage->shapeInstance = esShapeInstance;
   castsShadow = 1;

   weaponArray->buildWeaponSlotsFromInventory( definition()->hardPoints );
   esDamageRecord.appendShapeNodePair( 0, esShapeInstance );
   esDamageRecord.buildShapeNodeAndSequenceLists(
                                           SimGame::get()->getManager( SimGame::SERVER ) == manager,
                                           isLocallyOwned(),
                                           &definition()->components,
                                           &definition()->configurations );
   resizeNodeArrayForShape();

   loadThread = esShapeInstance->CreateThread();
   loadThread->SetSequence( 1, 0.0f, true );

   podEntries[ 0 ] = 0;
   podEntries[ 1 ] = 0;
   podEntries[ 2 ] = 0;
   podEntries[ 3 ] = 0;
   controlEntry = 0;

   for( Int32 i = 0; i < 4; i++ )
   {
      if( esDamageRecord.isKeyMapped( flCtlCodes[ i ] ) )
         ctlEntries[ i ] = esDamageRecord.findEntryByCode( flCtlCodes[ i ] );
      else
         ctlEntries[ i ] = 0;
   }

   if( esDamageRecord.isKeyMapped( 0x32 ) )
      controlEntry = esDamageRecord.findEntryByCode( 0x32 );

   for( Int32 i = 0; i < definition()->podCount; i++ )
   {
      Int32 node;

      podThreads[ i ] = 0;
      if( esDamageRecord.isKeyMapped( flPodCodes[ i ] ) )
         podEntries[ i ] = esDamageRecord.findEntryByCode( flPodCodes[ i ] );

      switch( i )
      {
         case 0:  node = esShapeInstance->getShape().findNode( "Left_PodA0" );   break;
         case 1:  node = esShapeInstance->getShape().findNode( "Right_PodA0" );  break;
         case 2:  node = esShapeInstance->getShape().findNode( "Left_PodB0" );   break;
         case 3:  node = esShapeInstance->getShape().findNode( "Right_PodB0" );  break;
         default: node = -1;
      }

      // Original: no node >= 0 test.  -1 indexes [table - 4], as in the original.
      TS::ShapeInstance::NodeInstance *nodeInst = esShapeInstance->getNode( node );
      if( nodeInst->fObjectList.size() != 0 )
      {
         Box3F   box;

         esShapeInstance->getNode( node )->fObjectList[ 0 ]->getBox( esShapeInstance, box );
         Point3F pt = box.fMin + box.fMax;
         pt.x *= 0.5f;
         pt.y *= 0.5f;
         pt.z *= 0.5f;
         pt.z = box.fMin.z;
         pt.x += definition()->podOffsets[ i ].x;
         pt.y += definition()->podOffsets[ i ].y;
         pt.z += definition()->podOffsets[ i ].z;
         m_mul( pt, *esShapeInstance->getNode( node )->fpTransform, &podPoints[ i ] );
      }
      else
         podPoints[ i ] = nodeInst->fpTransform->p;
   }

   soundOn = 0;
   spawnIntoWorld();
}

// The Tank's twin over the flyer registry, a console command handler.  Exactly one argument, the
// definition key; anything else prints the usage and refuses.  The key is resolved through the
// flyer registry and the answer is not null-tested; the definition's default weapons go to the
// WeaponArray as the Pascal type list (the count byte, then the weapons) and its default
// mountables to the mount list, neither bounded by its destination; then the object's own
// onProcessArguments slot runs with the key, parsed a second time (the key is not cached).
//@WRITTEN 0x004439a4 Flyer::processArguments
bool Flyer::processArguments( int argc, const char **argv )
{
   if( argc != 1 )
   {
      CMDConsole::getLocked()->printf( "Flyer: one argment required (base tag)" );
      return false;
   }

   FlyerDefinition *def = findFlyerDefinition( atoi( argv[ 0 ] ) );
   if( !def ) return false;   // stable build: no such vehicle
   Int32           i;
   SSMountTypeList list;
   list.bytes[ 0 ] = def->hardPoints.size();
   for( i = 0; i < list.bytes[ 0 ]; )
   {
      list.bytes[ 1 + i ] = def->defaultWeapons[ i ];
      i++;
   }
   weaponArray->setTypeList( &list );

   for( i = 0; i < def->mountPointDefinitions.size(); )
   {
      mountState.mountCodes[ i ] = def->defaultMountables[ i ];
      i++;
   }

   loadShape( atoi( argv[ 0 ] ) );
   return true;
}

// The demo writer.  A null recorder lookup means this object is not being recorded, and then
// nothing happens (not even the sub-tag); otherwise the sub-tag byte 1 and eight dwords: the three
// Euler angles of the transform, the three velocity floats, and the first two components of the aim
// triple (the third is not recorded).  Each value is copied into its own scratch slot and written
// through the recorder; the reads of the Flyer are interleaved with the writes.
//@WRITTEN 0x00443a60 Flyer::recordDemoState
void Flyer::recordDemoState()
{
   StreamIO *rec = ownerPsc->recordPacketEvent( this );
   if( rec )
   {
      UInt8 subTag = 1;
      rec->write( 1, &subTag );

      Int32  slot[ 8 ];
      EulerF euler;
      euler.set( publishedTransform );

      slot[ 0 ] = (Int32 &) euler.x;
      rec->write( 4, &slot[ 0 ] );
      slot[ 1 ] = (Int32 &) euler.y;
      rec->write( 4, &slot[ 1 ] );
      slot[ 2 ] = (Int32 &) euler.z;
      rec->write( 4, &slot[ 2 ] );
      slot[ 3 ] = (Int32 &) aVelocity.x;
      rec->write( 4, &slot[ 3 ] );
      slot[ 4 ] = (Int32 &) aVelocity.y;
      rec->write( 4, &slot[ 4 ] );
      slot[ 5 ] = (Int32 &) aVelocity.z;
      rec->write( 4, &slot[ 5 ] );
      slot[ 6 ] = (Int32 &) aimAngles.x;
      rec->write( 4, &slot[ 6 ] );
      slot[ 7 ] = (Int32 &) aimAngles.y;
      rec->write( 4, &slot[ 7 ] );
   }
}

// The demo reader, the counterpart of recordDemoState.  Eight four-byte reads straight into the
// object's own storage (no scratch; the writer copies each value first): the six attitude values
// and the two scaled values that unpackUpdate's packet fills, so playing a demo drives a Flyer
// through the storage a network update does.  The received-time latch is set unconditionally; no
// read is checked.
//@WRITTEN 0x00443b74 Flyer::readDemoState
void Flyer::readDemoState( StreamIO *stream )
{
   float *dest;
   dest = &rxAngles.x;  stream->read( 4, dest );
   dest = &rxAngles.y;  stream->read( 4, dest );
   dest = &rxAngles.z;  stream->read( 4, dest );
   dest = &rxAngleRates.x;  stream->read( 4, dest );
   dest = &rxAngleRates.y;  stream->read( 4, dest );
   dest = &rxAngleRates.z;  stream->read( 4, dest );
   dest = &rxScaled[ 0 ];  stream->read( 4, dest );
   dest = &rxScaled[ 1 ];  stream->read( 4, dest );
   rxTimeValid = 1;
}


