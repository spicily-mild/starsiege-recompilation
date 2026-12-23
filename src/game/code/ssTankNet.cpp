//
// replicateSpawnState, packUpdate, unpackUpdate, the vehicle-state pair, read, write, loadShape, processArguments, recordDemoState and
// the 'TANK' registration, _STCON0_ and its data (the persistent-tag object, then the string pool that starts
// "Tank: one argment required").  The first module, tank.cpp, ends with createAnimationThreads and keeps the earlier
// pool (head0, the Seq.. names).
//

#include <ssControlAxisQueries.h>
#include <ssAngles.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <netGhostManager.h>
#include <simTerrain.h>

#include <tankProcessQuery.h>
#include <tank.h>
#include <simGame.h>
#include <vehicleRenderImage.h>
#include <weaponArray.h>
#include <ssAiManeuver.h>
#include <FearPlayerPSC.h>
static inline Bool tkStreamRead ( StreamIO &io, int size, void *d )       { return io.read( size, d ); }
static inline Bool tkStreamWrite( StreamIO &io, int size, const void *d ) { return io.write( size, d ); }
//---------------------------------------------------------------------------------------------
// record the live Tank heading and control state when a demo is recording.


// The quantiser: fills the integer block that packUpdate sends and flags what changed. Herc and Flyer
// have twins. It is called from the per-tick path, from spawnIntoWorld and from the warp. The rate gate
// is 0.0167f, not 1/60, and it is total: under it nothing is written, not even the stamp. The angle
// encoders keep the whole chain in long double up to the float store and wrap with a float to int
// truncation; the heading (8 bits) and the range (5 bits) go unwrapped, and their pair flags itself
// through an immediate setMaskBits( NetMaskRangePair ), not through the mask. 0x8000 is or'd in twice, the second
// time unconditionally: the first is dead, kept.
//@WRITTEN 0x00436b28 Tank::replicateSpawnState
void Tank::replicateSpawnState()
{
   if( snapshotTimeSlice.lastSlice - lastReplicateTime.value < 0.0167f )
      return;
   lastReplicateTime.value = snapshotTimeSlice.lastSlice;
   UInt32 mask = 0;

   curTimeScaled = (Int32) ( snapshotTimeSlice.lastSlice * 256.0f );

   {
      float t = (float) ( ( computeHeadingFromVector( &publishedTransform ) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) );
      curTransformHeading = (Int32) ( ( t > 1.0f ? t - (Int32) t
                                         : t < -1.0f ? t - ( (Int32) t - 1 )
                                                      : t ) * 65534.0f + 0.5f );
   }
   {
      float t = (float) ( ( aVelocity[ 2 ] + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) );
      curYawRate = (Int32) ( ( t > 1.0f ? t - (Int32) t
                                         : t < -1.0f ? t - ( (Int32) t - 1 )
                                                      : t ) * 65534.0f + 0.5f );
   }
   if( curTransformHeading != sentTransformHeading || curYawRate != sentYawRate )
   {
      sentTransformHeading = curTransformHeading;
      mask |= NetMaskHeadingAngle;
      sentYawRate = curYawRate;
   }

   curSteer = (Int32) ( ( 1.0f + steerCommand ) * 0.5f * 62.0f + 0.5f );
   if( curSteer != sentSteer )
   {
      sentSteer = curSteer;
      mask |= NetMaskSteerCommand;
   }

   curAimAngle = (Int32) ( ( aimAngles.x + aimLimits.x ) / ( 2.0f * aimLimits.x ) * 30.0f + 0.5f );
   curHullHeading = (Int32) ( ( hullHeading + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) * 254.0f + 0.5f );
   if( curAimAngle != sentAimAngle || curHullHeading != sentHullHeading )
   {
      sentAimAngle = curAimAngle;
      sentHullHeading = curHullHeading;
      setMaskBits( NetMaskRangePair );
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

   curVelocity.x = (Int32) ( ( lVelocity.x + 64.0f ) * 32.0f );
   curVelocity.y = (Int32) ( ( lVelocity.y + 64.0f ) * 32.0f );
   curVelocity.z = (Int32) ( ( lVelocity.z + 64.0f ) * 32.0f );
   if( curVelocity != sentVelocity )
   {
      sentVelocity = curVelocity;
      mask |= NetMaskVelocity;
   }

   curThrottle = (Int32) ( ( 1.0f + throttle ) * 0.5f * 62.0f + 0.5f );
   if( curThrottle != sentThrottle )
   {
      sentThrottle = curThrottle;
      mask |= NetMaskThrottle;
   }
   mask |= NetMaskThrottle;
   setMaskBits( mask );
}

static inline bool taskOwnerHasTask( const SSAiTaskOwner *owner )
{
   return owner->stamps.taskType == SSAiTaskOwner::AiTaskNone ? false : true;
}

// Writes the quantised block replicateSpawnState fills, and returns the base's result unchanged. The
// base is called qualified. The two ends select their side on different bits: this writer on ghost bit 4,
// unpackUpdate on bit 0. Side 1 (bit 4 set) writes the angles group, then the extra-payload group;
// side 2 writes the pitch pair first. The common tail mirrors unpackUpdate's. It writes no floats: every
// payload is an already quantised integer. The last two clears are two instructions and must stay two.
//@WRITTEN 0x00436f08 Tank::packUpdate
DWORD Tank::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs )
{
   const DWORD ret = Vehicle::packUpdate( gm, mask, bs );

   if( ( mask & NetMaskInitial ) && testGhostBit( 4 ) )
      bs->writeInt( curTransformHeading, 16 );

   if( testGhostBit( 4 ) )
   {
      if( bs->writeFlag( taskOwnerHasTask( (const SSAiTaskOwner *) taskController ) ) )
      {
         if( bs->writeFlag( ( mask & NetMaskHeadingAngle ) != 0 ) )
         {
            bs->writeInt( curTransformHeading, 16 );
            bs->writeInt( curYawRate, 16 );
         }
         if( bs->writeFlag( ( mask & NetMaskSteerCommand ) != 0 ) )
            bs->writeInt( curSteer, 6 );
      }
      if( bs->writeFlag( testGhostBit( 0x10 ) ) )
         if( bs->writeFlag( ( mask & NetMaskRangePair ) != 0 ) )
         {
            bs->writeInt( curAimAngle, 5 );
            bs->writeInt( curHullHeading, 8 );
         }
   }
   else
   {
      if( bs->writeFlag( ( mask & NetMaskRangePair ) != 0 ) )
      {
         bs->writeInt( curAimAngle, 5 );
         bs->writeInt( curHullHeading, 8 );
      }
      if( bs->writeFlag( ( mask & NetMaskHeadingAngle ) != 0 ) )
      {
         bs->writeInt( curTransformHeading, 16 );
         bs->writeInt( curYawRate, 16 );
      }
      if( bs->writeFlag( ( mask & NetMaskSteerCommand ) != 0 ) )
         bs->writeInt( curSteer, 6 );
   }

   if( bs->writeFlag( ( mask & NetMaskPosition ) != 0 ) )
      positionRecord.packPosition( bs, ( mask & ( NetMaskInitial | NetMaskPositionReset ) ) != 0 );
   if( bs->writeFlag( ( mask & NetMaskVelocity ) != 0 ) )
   {
      bs->writeInt( curVelocity.x, 12 );
      bs->writeInt( curVelocity.y, 12 );
      bs->writeInt( curVelocity.z, 12 );
   }
   bs->writeInt( curTimeScaled, 10 );
   if( bs->writeFlag( ( mask & NetMaskThrottle ) != 0 ) )
      bs->writeInt( curThrottle, 6 );
   bs->writeInt( destructionState, 2 );

   vehicleStateFlags &= ~2u;
   vehicleStateFlags &= ~4u;
   return ret;
}

// Each received code is scaled by an inline taking it as an Int32: every conversion gets its own int slot,
// where a cast in place shares one compiler temporary.
// The compiler turns the division into a multiply by its own long-double reciprocal, pooled after the function.
static inline long double decode16( Int32 code ) { return (long double) code / 65534.0L; }

static inline long double decodeControlAxis( Int32 code )  { return (long double) code / 62.0L; }

static inline long double decodeAimFraction( Int32 code )  { return (long double) code / 30.0L; }

static inline long double decode8( Int32 code )  { return (long double) code / 254.0L; }

// Tank-specific ghost update follows the common Vehicle packet.
//@WRITTEN 0x004371e8 Tank::unpackUpdate
void Tank::unpackUpdate( Net::GhostManager *ghostManager, BitStream *stream )
{
   updateAgeTimer.reset();
   Vehicle::unpackUpdate( ghostManager, stream );
   if( Net::getLastError()[0] )     // stable build: Vehicle refused the create (unknown definition): the rest is not read
      return;
#line 199
   if( manager == 0 ) {
      if( isLocallyOwned() ) {
         snapHeading = (float) ( (double) ( decode16( stream->readInt( 16 ) ) ) * SS_TWO_PI - M_PI );
         netFlags.set( 0x20 );
         commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED );
      }
      positionRecord.terrain = static_cast<SimTerrain *>( ghostManager->getManager()->findObject( SimTerrainId ) );
      initialSnapshotReceived = 1;
   }
   if( isLocallyOwned() ) {
      if( demoRecordingActive )
         recordDemoState();
      remoteTaskActive = stream->readFlag();
      if( remoteTaskActive ) {
         if( stream->readFlag() ) {
            snapHeading = (float) ( (double) ( decode16( stream->readInt( 16 ) ) ) * SS_TWO_PI - M_PI );
            snapYawRate = (float) ( (double) ( decode16( stream->readInt( 16 ) ) ) * SS_TWO_PI - M_PI );
         }
         if( stream->readFlag() )
            snapSteer = (float) ( decodeControlAxis( stream->readInt( 6 ) ) * 2.0f - 1.0f );
      }
      vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, stream->readFlag() );
      if( vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) && stream->readFlag() ) {
         snapAimAngle = (float) ( decodeAimFraction( stream->readInt( 5 ) ) * 2.0f * aimLimits.x - aimLimits.x );
         snapHullHeading = (float) ( (double) ( decode8( stream->readInt( 8 ) ) ) * SS_TWO_PI - SS_TWO_PI );
      }
   } else {
      if( stream->readFlag() ) {
         snapAimAngle = (float) ( decodeAimFraction( stream->readInt( 5 ) ) * 2.0f * aimLimits.x - aimLimits.x );
         snapHullHeading = (float) ( (double) ( decode8( stream->readInt( 8 ) ) ) * SS_TWO_PI - M_PI );
      }
      if( stream->readFlag() ) {
         snapHeading = (float) ( (double) ( decode16( stream->readInt( 16 ) ) ) * SS_TWO_PI - M_PI );
         snapYawRate = (float) ( (double) ( decode16( stream->readInt( 16 ) ) ) * SS_TWO_PI - M_PI );
      }
      if( stream->readFlag() )
         snapSteer = (float) ( decodeControlAxis( stream->readInt( 6 ) ) * 2.0f - 1.0f );
   }
   if( stream->readFlag() ) {
      positionRecord.unpack( stream );
      snapPosition = positionRecord.position;
   }
   if( stream->readFlag() ) {
      snapVelocity.x = (float) stream->readInt( 12 ) * 0.03125f - 64.0f;
      snapVelocity.y = (float) stream->readInt( 12 ) * 0.03125f - 64.0f;
      snapVelocity.z = (float) stream->readInt( 12 ) * 0.03125f - 64.0f;
   }
   bool warp = false;
   if( manager ) {
      Point3F delta = snapPosition - publishedTransform.p;
      if( m_dot( delta, delta ) > 40000.0f )
         warp = true;
   }
   snapSampleTime = (float) stream->readInt( 10 ) * SS_SNAPSHOT_TIME_STEP;
   if( manager == 0 || warp )
      prevSampleTime = snapSampleTime;
   else {
      Int32 whole = (Int32) prevSampleTime;
      float fraction = prevSampleTime - (float) whole;
      Int32 remainder = whole % 4;
      if( (float) remainder + fraction > snapSampleTime )
         snapSampleTime = (float) ( whole / 4 + 1 ) * 4.0f + snapSampleTime;
      else
         snapSampleTime = (float) ( whole / 4 ) * 4.0f + snapSampleTime;
   }
   snapshotReceived = 1;
   if( manager == 0 ) {
      EulerF angles( 0.0f, 0.0f, snapHeading );
      TMat3F matrix( angles, snapPosition );
      processEvent( &SimObjectTransformEvent( matrix ) );
   }
   if( warp ) {
      publishedTransform.p = snapPosition;
      SimMovement::setTransform( publishedTransform );
   }
   if( stream->readFlag() )
      snapThrottle = (float) ( decodeControlAxis( stream->readInt( 6 ) ) * 2.0f - 1.0f );
   destructionState = stream->readInt( 2 );
   if( destructionState )
      stopLoopingSound();
}

// The base writer, then, unless bit 4 of the state flags is up (tested as a byte), the aim pitch and
// the hull heading as two 10-bit codes when either moved.
//@WRITTEN 0x00437b90 Tank::packVehicleState
void Tank::packVehicleState( BitStream *bs )
{
   Vehicle::packVehicleState( bs );
   if( testVehicleStateByteFlag( 0x10 ) )
   {
      bs->writeFlag( false );
   }
   else
   {
      Point2I q;
      q.x = (Int32) ( ( aimAngles.x + aimLimits.x ) / ( 2.0f * aimLimits.x )
                      * 1022.0f + 0.5f );
      q.y = (Int32) ( ( hullHeading + M_PI ) * ( 1.0L / ( 2.0L * M_PI ) )
                      * 1022.0f + 0.5f );
      if( bs->writeFlag( q.x != quantState.lastSentPair.x || q.y != quantState.lastSentPair.y ) )
      {
         quantState.lastSentPair = q;
         bs->writeInt( q.x, 10 );
         bs->writeInt( q.y, 10 );
      }
   }
}

// A 10-bit aim code as a fraction of its range (the original reader's 80-bit 1/1022).
static inline long double decodeAimCode( Int32 code )
{
   return (long double) code * ( 1.0L / 1022.0L );
}

// The base reader, then the aim pitch and hull heading when flagged. The decodes are
// `raw * (1/1022) * 2.0f * limit - limit` and `raw * (1/1022) * 2pi - pi`; the sender's cache is not touched.
//@WRITTEN 0x00437ca0 Tank::unpackVehicleState
void Tank::unpackVehicleState( BitStream *bs )
{
   Vehicle::unpackVehicleState( bs );
   if( bs->readFlag() )
   {
      aimAngles.x = (float) ( decodeAimCode( bs->readInt( 10 ) ) * 2.0f * aimLimits.x - aimLimits.x );
      hullHeading = (float) ( (double) decodeAimCode( bs->readInt( 10 ) ) * SS_TWO_PI - M_PI );
   }
}

IMPLEMENT_PERSISTENT_TAGS( Tank, FOURCC( 'T', 'A', 'N', 'K' ), 0x10b );

//@WRITTEN 0x00437d7c Tank::read
Persistent::Base::Error Tank::read( StreamIO &sio, int version, int user )
{
   LZHRStream lzh( sio );

   const Persistent::Base::Error err = Vehicle::read( lzh, version, user );
   if( err )
      return err;

   UInt8 b;
   tkStreamRead( lzh, 1, &b );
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

// Tank::read's twin: the stream is wrapped in an LZH compressor, Vehicle::write runs over the wrapper,
// one more byte (the constant 1) follows, then detach, then the caller's stream status. Vehicle's error
// is returned unexamined when non-zero (the wrapper is destroyed on both paths).
//@WRITTEN 0x00437e10 Tank::write
Persistent::Base::Error Tank::write( StreamIO &sio, int version, int user )
{
   LZHWStream lzh( sio );

   const Persistent::Base::Error err = Vehicle::write( lzh, version, user );
   if( err )
      return err;

   UInt8 b = 1;
   tkStreamWrite( lzh, 1, &b );
   lzh.detach();

   return sio.getStatus() == STRM_OK ? Persistent::Base::Ok : Persistent::Base::WriteError;
}

// Herc's loadHercShape but for the definition lookup. No branch tests anything the lookup or the load
// can leave null: an unknown key records the id and then faults at the first read of the definition, a
// null manager or resource manager faults, and the previous shape instance is never deleted (the
// previous handle is unlocked after the new load, with no zero store). The routine returns nothing.
//@WRITTEN 0x00437e9c Tank::loadShape
void Tank::loadShape( Int32 key )
{
   definitionId = key;
   vehicleDefinition = (VehicleDefinition *) findVehicleShapeRecordByKey( key );

   ResourceManager *rm = SimResource::get( manager );
   shapeHandle = rm->load( vehicleDefinition->shapeName, true );
   esShapeInstance = new ESShapeInstance( shapeHandle, *rm );
   if( clientRenderImage )
      clientRenderImage->shapeInstance = esShapeInstance;
   castsShadow = 1;

   weaponArray->buildWeaponSlotsFromInventory( vehicleDefinition->hardPoints );
   esDamageRecord.appendShapeNodePair( 0, esShapeInstance );
   esDamageRecord.buildShapeNodeAndSequenceLists(
                                           SimGame::get()->getManager( SimGame::SERVER ) == manager,
                                           isLocallyOwned(),
                                           &vehicleDefinition->components,      // push 0x138 first (argument 4, -pr pushes left to right)
                                           &vehicleDefinition->configurations );
   resizeNodeArrayForShape();
   spawnIntoWorld();
}

// Takes exactly one argument, the definition key; anything else prints the usage (the original's
// "argment" spelling kept) and refuses. The key is resolved through the tank registry and the answer is
// not null-tested; the definition's default weapons go to the WeaponArray as the Pascal type list and its
// default mountables to the mountable list, as in initState; then the shape loader runs with the key,
// parsed a second time.
//@WRITTEN 0x00437fd4 Tank::processArguments
bool Tank::processArguments( int argc, const char **argv )
{
   if( argc != 1 )
   {
      CMDConsole::getLocked()->printf( "Tank: one argment required (base tag)" );
      return false;
   }

   VehicleDefinition *def =
      (VehicleDefinition *) findVehicleShapeRecordByKey( atoi( argv[ 0 ] ) );
   if( !def ) return false;   // stable build: no such vehicle, as Herc and Flyer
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

//@WRITTEN 0x00438090 Tank::recordDemoState
void Tank::recordDemoState()
{
   StreamIO *stream = ownerPsc->recordPacketEvent( this );
   if( stream ) {
      UInt8 tag = 1;
      stream->write( 1, &tag );
      float heading = computeHeadingFromVector( &publishedTransform );
      stream->write( 4, &heading );
      float angularVelocity = aVelocity.z;
      stream->write( 4, &angularVelocity );
      float steering = steerCommand;
      stream->write( 4, &steering );
      float aim = aimAngles.x;
      stream->write( 4, &aim );
      float yaw = hullHeading;
      stream->write( 4, &yaw );
   }
}

// The reader that pairs with recordDemoState: the five floats of the record, then the received latch.
//@ 0x00438150
void Tank::readDemoState( StreamIO *stream )
{
   float *dest;
   dest = &snapHeading;  stream->read( 4, dest );
   dest = &snapYawRate;  stream->read( 4, dest );
   dest = &snapSteer;  stream->read( 4, dest );
   dest = &snapAimAngle;  stream->read( 4, dest );
   dest = &snapHullHeading;  stream->read( 4, dest );
   snapshotReceived = 1;
}

