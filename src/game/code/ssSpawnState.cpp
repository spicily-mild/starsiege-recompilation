//
// ssSpawnState.cpp -- spawn-time vehicle state, recovered from Starsiege.exe.
//
// Seven functions, all read whole before being written, with the original address on every
// non-obvious line.
//
//    937 bytes   (see the extent note below)
//    505
//    0x0c 200
//    200
//    0x1c 200
//    117
//    108
//
// Six of the seven spans agree to within the trailing alignment padding; the seventh does not.
// 's json span is 1004 bytes and its real extent is 937, ending at the `ret` at
// The 67 bytes the span over-reaches are not a function -- they are this routine's own
// constant pool, which includes an 80-bit TBYTE. Reading to the json span
// would have disassembled float constants as code.
//
// What is read and what is inferred.  Every field offset, every mask, every constant below was read
// off the instruction that writes it.  Three things are inferred and are labelled at their sites:
// rather than guesses: createCollisionImages and detectPositionChange.
//
// Grepped first, and it paid. Four of the seven write an object batch E had already recovered as
// TimedTransition.
//
#include <grdFile.h>        // its default-argument literals (.dtb .dtf .sae) open the string pool
#include <ssControlAxisQueries.h>    // the header statics lead the module, in the original order
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

// <ml.h> and not <m_mat3.h> directly: m_mat3.h's inline bodies call m_sincos, m_cross and m_mul,
// and ml.h is the header that puts those in scope in the order the tree expects.
#include <netGhostManager.h>
#include <ssOnAddInit.h>
#include <simTerrain.h>
#include <weaponArray.h>
#include <simGame.h>
#include <vehicleRenderImage.h>
#include <ssSpawnState.h>



//---------------------------------------------------------------------------------------------
// Byte-offset accessors.  These routines address the original object by offset because that is what
// the disassembly does and because SSHercObject is offset-mapped -- ssVehicleClass.h records what
// appending a member to that class costs, and none of these fields may move.
#include <herc.h>
#include <FearPlayerPSC.h>

static inline Int32 sFtol( long double v ) { return (Int32) v; }


// Tank::replicateSpawnState's twin, and like it the quantiser: it fills the integer block that
// packUpdate sends, flags what changed and hands the mask to setMaskBits.  Its callers are
// spawnIntoWorld, advanceAimingObjectTick, maybeUpdateLocomotionAnimation and
// warpMovementToEventTransform.
//@WRITTEN 0x004a4c04 Herc::replicateSpawnStateAndMark
void Herc::replicateSpawnStateAndMark()
{
   if( snapshotTimeSlice.lastSlice - lastReplicateTime.value < 0.0167f )
      return;
   lastReplicateTime.value = snapshotTimeSlice.lastSlice;
   UInt32 mask = 0;

   curTimeScaled = (Int32) ( snapshotTimeSlice.lastSlice * 256.0f );

   {
      float t = (float) ( ( computeHeadingFromVector( &publishedTransform ) + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) );
      curHeadingQuant = (Int32) ( ( t > 1.0f ? t - (Int32) t
                                       : t < -1.0f ? t - ( (Int32) t - 1 )
                                                    : t ) * 65534.0f + 0.5f );
   }
   {
      float t = (float) ( ( aVelocity[ 2 ] + M_PI ) * ( 1.0L / ( 2.0 * M_PI ) ) );
      curAngleQuant = (Int32) ( ( t > 1.0f ? t - (Int32) t
                                    : t < -1.0f ? t - ( (Int32) t - 1 )
                                                 : t ) * 65534.0f + 0.5f );
   }
   if( curHeadingQuant != sentHeadingQuant || curAngleQuant != sentAngleQuant )
   {
      sentHeadingQuant = curHeadingQuant;
      mask |= NetMaskHeadingAngle;
      sentAngleQuant = curAngleQuant;
   }

   curSteerCommand = (Int32) ( ( 1.0f + steerCommand ) * 0.5f * 62.0f + 0.5f );
   if( curSteerCommand != sentSteerCommand )
   {
      sentSteerCommand = curSteerCommand;
      mask |= NetMaskSteerCommand;
   }

   curRangePairQuant.x = (Int32) ( ( aimAngles.x + aimLimits.x ) / ( 2.0f * aimLimits.x ) * 30.0f + 0.5f );
   curRangePairQuant.y = (Int32) ( ( aimAngles.z + aimLimits.z ) / ( 2.0f * aimLimits.z ) * 30.0f + 0.5f );
   if( curRangePairQuant != sentRangePairQuant )
   {
      sentRangePairQuant = curRangePairQuant;
      mask |= NetMaskRangePair;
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

   curVelocityQuant.x = (Int32) ( ( lVelocity[ 0 ] + 64.0f ) * 32.0f );
   curVelocityQuant.y = (Int32) ( ( lVelocity[ 1 ] + 64.0f ) * 32.0f );
   curVelocityQuant.z = (Int32) ( ( lVelocity[ 2 ] + 64.0f ) * 32.0f );
   if( curVelocityQuant != sentVelocityQuant )
   {
      sentVelocityQuant = curVelocityQuant;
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

// The SimNetObject::packUpdate override.  gm->getOwner()->getId() is the origin PacketStream's
// id, the receiving client's id.
//@WRITTEN 0x004a4ff0 Herc::packUpdate
DWORD Herc::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs )
{
   const DWORD ret = Vehicle::packUpdate( gm, mask, bs );

   if( mask & Vehicle::NetMaskInitial )
   {
      UInt8 *block = (UInt8 *) &packedStatus;
      packAnimationStatus( block );
      bs->write( 0x1c, block );
      if( testGhostBit( 4 ) )
         bs->writeInt( curHeadingQuant, 16 );
   }

   if( testGhostBit( 4 ) )
   {
      if( bs->writeFlag( taskOwnerHasTask( (const SSAiTaskOwner *) taskController ) ) )
      {
         if( bs->writeFlag( ( mask & Vehicle::NetMaskHeadingAngle ) != 0 ) )
         {
            bs->writeInt( curHeadingQuant, 16 );
            bs->writeInt( curAngleQuant, 16 );
         }
         if( bs->writeFlag( ( mask & Vehicle::NetMaskSteerCommand ) != 0 ) )
            bs->writeInt( curSteerCommand, 6 );
      }
      if( bs->writeFlag( testGhostBit( 0x10 ) ) )
         if( bs->writeFlag( ( mask & Vehicle::NetMaskRangePair ) != 0 ) )
         {
            bs->writeInt( curRangePairQuant[ 0 ], 5 );
            bs->writeInt( curRangePairQuant[ 1 ], 5 );
         }
   }
   else
   {
      if( bs->writeFlag( ( mask & Vehicle::NetMaskRangePair ) != 0 ) )
      {
         bs->writeInt( curRangePairQuant[ 0 ], 5 );
         bs->writeInt( curRangePairQuant[ 1 ], 5 );
      }
      if( bs->writeFlag( ( mask & Vehicle::NetMaskHeadingAngle ) != 0 ) )
      {
         bs->writeInt( curHeadingQuant, 16 );
         bs->writeInt( curAngleQuant, 16 );
      }
      if( bs->writeFlag( ( mask & Vehicle::NetMaskSteerCommand ) != 0 ) )
         bs->writeInt( curSteerCommand, 6 );
   }

   bs->writeFlag( contact );
   if( bs->writeFlag( ( mask & Vehicle::NetMaskPosition ) != 0 ) )
      positionRecord.packPosition( bs, ( mask & ( Vehicle::NetMaskInitial | Vehicle::NetMaskPositionReset ) ) != 0 );
   if( bs->writeFlag( ( mask & Vehicle::NetMaskVelocity ) != 0 ) )
   {
      bs->writeInt( curVelocityQuant[ 0 ], 12 );
      bs->writeInt( curVelocityQuant[ 1 ], 12 );
      bs->writeInt( curVelocityQuant[ 2 ], 12 );
   }
   bs->writeInt( curTimeScaled, 10 );
   if( bs->writeFlag( ( mask & Vehicle::NetMaskThrottle ) != 0 ) )
      bs->writeInt( curThrottle, 6 );
   bs->writeInt( destructionState, 2 );

   vehicleStateFlags &= ~2u;
   vehicleStateFlags &= ~4u;
   return ret;
}

static inline float dequantHeading( Int32 q )
{
   return q / 65534.0 * ( 2.0 * M_PI ) - M_PI;
}

static inline float dequantUnit6( Int32 q )
{
   return q / 62.0 * 2.0f - 1.0f;
}

static inline float dequantSpan5( Int32 q )
{
   return q / 30.0 * 2.0f;
}

// The parent's record first, then the herc's own: on a create the packed animation status and the
// terrain, then the movement snapshot in one of two encodings chosen by the locally-owned bit the
// parent read.
void Herc::unpackUpdate( Net::GhostManager *gm, BitStream *bs )
{
   updateAgeTimer.reset();
   Parent::unpackUpdate( gm, bs );
   if( Net::getLastError()[0] )     // stable build: Vehicle refused the create (unknown definition): the rest is not read
      return;
#line 233

   if( manager == 0 )
   {
      packedStatusValid = 1;
      bs->read( sizeof( packedStatus ), &packedStatus );
      // stable build: the three movement-mode nibbles index ssHercMovementModes (two per mode) and
      // modeInverseRate; a stock server packs only the modes MoveWalk..MoveLanded.  A record with any
      // other mode is an invalid packet (the sequence and transitions are held in applyPackedAnimationStatus).
      if( ( ( packedStatus.indices >> 8 ) & 0xf ) > MoveLanded ||
          ( ( packedStatus.indices >> 4 ) & 0xf ) > MoveLanded ||
          (   packedStatus.indices        & 0xf ) > MoveLanded )
      {
         Net::setLastError( "Invalid packet." );
         return;
      }
#line 238
      if( isLocallyOwned() )
         snapshotHeading = dequantHeading( bs->readInt( 16 ) );
      if( isLocallyOwned() )
      {
         netFlags.set( PolledGhost );
         commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED );
      }
      positionRecord.terrain = static_cast<SimTerrain *>( gm->getManager()->findObject( SimTerrainId ) );
   }

   if( isLocallyOwned() )
   {
      if( demoRecordingActive )
         recordDemoState();
      aimGate = bs->readFlag();
      if( aimGate )
      {
         if( bs->readFlag() )
         {
            snapshotHeading = dequantHeading( bs->readInt( 16 ) );
            snapshotTurnRate = dequantHeading( bs->readInt( 16 ) );
         }
         if( bs->readFlag() )
            snapshotSteer = dequantUnit6( bs->readInt( 6 ) );
      }
      vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, bs->readFlag() );
      if( vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) && bs->readFlag() )
      {
         snapshotAimYaw = dequantSpan5( bs->readInt( 5 ) ) * aimLimits.x - aimLimits.x;
         snapshotAimPitch = dequantSpan5( bs->readInt( 5 ) ) * aimLimits.z - aimLimits.z;
      }
   }
   else
   {
      if( bs->readFlag() )
      {
         snapshotAimYaw = dequantSpan5( bs->readInt( 5 ) ) * aimLimits.x - aimLimits.x;
         snapshotAimPitch = dequantSpan5( bs->readInt( 5 ) ) * aimLimits.z - aimLimits.z;
      }
      if( bs->readFlag() )
      {
         snapshotHeading = dequantHeading( bs->readInt( 16 ) );
         snapshotTurnRate = dequantHeading( bs->readInt( 16 ) );
      }
      if( bs->readFlag() )
         snapshotSteer = dequantUnit6( bs->readInt( 6 ) );
   }

   airborneVeto = bs->readFlag();
   if( bs->readFlag() )
   {
      positionRecord.unpack( bs );
      snapshotPosition = positionRecord.position;
   }
   if( bs->readFlag() )
   {
      snapshotLinearVelocity.x = (float) bs->readInt( 12 ) * 0.03125f - 64.0f;
      snapshotLinearVelocity.y = (float) bs->readInt( 12 ) * 0.03125f - 64.0f;
      snapshotLinearVelocity.z = (float) bs->readInt( 12 ) * 0.03125f - 64.0f;
   }

   bool warp = false;
   if( manager )
   {
      Point3F delta = snapshotPosition - publishedTransform.p;
      if( m_dot( delta, delta ) > 40000.0f )
         warp = true;
   }
   snapshotStamp = (float) bs->readInt( 10 ) * SS_SNAPSHOT_TIME_STEP;
   if( manager == 0 || warp )
      trackLastStamp = snapshotStamp;
   else
   {
      // Unwrap against the previous stamp in whole turns of 4.
      Int32 whole = (Int32) trackLastStamp;
      float fraction = trackLastStamp - (float) whole;
      Int32 remainder = whole % 4;
      if( (float) remainder + fraction > snapshotStamp )
         snapshotStamp = (float) ( whole / 4 + 1 ) * 4.0f + snapshotStamp;
      else
         snapshotStamp = (float) ( whole / 4 ) * 4.0f + snapshotStamp;
   }
   trackedUpdatePending = 1;

   if( manager == 0 )
   {
      EulerF angles( 0.0f, 0.0f, snapshotHeading );
      TMat3F matrix( angles, snapshotPosition );
      SimObjectTransformEvent event( matrix );
      processEvent( &event );
   }
   if( warp )
   {
      publishedTransform.p = snapshotPosition;
      SimMovement::setTransform( publishedTransform );
   }

   if( bs->readFlag() )
      snapshotThrottle = dequantUnit6( bs->readInt( 6 ) );
   destructionState = bs->readInt( 2 );
}

// The base writer, then the two 10-bit aim codes when either moved.
//@WRITTEN 0x004a5d1c Herc::packVehicleState
void Herc::packVehicleState( BitStream *bs )
{
   Vehicle::packVehicleState( bs );
   // code = ftol( (a + r) / (2.0f * r) * 1022.0f + 0.5f )
   Point2I q;
   q.x = (Int32) ( ( aimAngles.x + aimLimits.x ) / ( 2.0f * aimLimits.x )
                   * 1022.0f + 0.5f );
   q.y = (Int32) ( ( aimAngles.z + aimLimits.z ) / ( 2.0f * aimLimits.z )
                   * 1022.0f + 0.5f );
   if( bs->writeFlag( q.x != quantState.lastSentPair.x || q.y != quantState.lastSentPair.y ) )
   {
      quantState.lastSentPair = q;
      bs->writeInt( q.x, 10 );
      bs->writeInt( q.y, 10 );
   }
}

static inline long double decodeAimCode( Int32 code )
{
   return (long double) code * ( 1.0L / 1022.0L );
}

// The base reader, then the reader of the delta block: each value is decoded as
// `raw * (1/1022) * 2.0f * h - h`.  The delta caches (quantState.lastSentPair) are the sender's
// and are not touched.
//@WRITTEN 0x004a5e00 Herc::unpackVehicleState
void Herc::unpackVehicleState( BitStream *bs )
{
   Vehicle::unpackVehicleState( bs );
   if( bs->readFlag() )
   {
      aimAngles.x = (float) ( decodeAimCode( bs->readInt( 10 ) ) * 2.0f
                              * aimLimits.x - aimLimits.x );
      aimAngles.z = (float) ( decodeAimCode( bs->readInt( 10 ) ) * 2.0f
                              * aimLimits.z - aimLimits.z );
   }
}


// over the herc-only table,
// ssHercInit.cpp; newHerc appends the original-layout record.
void *findGlobalRecordByKey( long key );

IMPLEMENT_PERSISTENT_TAGS( Herc, FOURCC( 'H', 'E', 'R', 'C' ), SSHercObjectPersTag );

static inline Bool hercStreamRead( StreamIO &io, int size, void *d )
{
   return io.read( size, d );
}

// The caller's stream is wrapped in an LZH decompressor and handed to Vehicle::read; a failure
// there is returned as it is, with the wrapper closed and no further read.  Then one more byte
// comes off the decompressor.
//@WRITTEN 0x004a5ed0 Herc::read
Persistent::Base::Error Herc::read( StreamIO &sio, int version, int user )
{
   LZHRStream lzh( sio );

   const Persistent::Base::Error err = Vehicle::read( lzh, version, user );
   if( err )
      return err;

   UInt8 b;
   hercStreamRead( lzh, 1, &b );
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

static inline Bool hercStreamWrite( StreamIO &io, int size, const void *d )
{
   return io.write( size, d );
}

//@WRITTEN 0x004a5f64 Herc::write
Persistent::Base::Error Herc::write( StreamIO &sio, int version, int user )
{
   LZHWStream lzh( sio );
   const Persistent::Base::Error err = Vehicle::write( lzh, version, user );
   if( err )
      return err;

   UInt8 b = 1;
   hercStreamWrite( lzh, 1, &b );
   lzh.detach();
   return sio.getStatus() == STRM_OK ? Persistent::Base::Ok : Persistent::Base::WriteError;
}


// The Tank's twin, with the herc registry lookup.  Nothing tests what the lookup or the load can
// leave null: an unknown key records the id and then faults at the first read of the definition,
// and the previous shape instance is never deleted.
//@WRITTEN 0x004a5ff0 Herc::loadShape
void Herc::loadShape( Int32 key )
{
   Parent::definitionId = key;
   vehicleDefinition = (VehicleDefinition *) findGlobalRecordByKey( key );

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
                                           &vehicleDefinition->components,
                                           &vehicleDefinition->configurations );
   resizeNodeArrayForShape();
   spawnIntoWorld();
}


// Tank::processArguments's twin with the Herc's own registry lookup and usage string.  The record
// is not null-tested.  The weapon type list (a count byte, then one byte per hard point) goes to
// the WeaponArray, the default mountables follow, and the shape loader runs last on a second
// parse of argv[0].
//@WRITTEN 0x004a6128 Herc::processArguments
bool Herc::processArguments( int argc, const char **argv )
{
   if( argc != 1 )
   {
      Console->printf( "Herc: one argment required (base tag)" );
      return false;
   }

   VehicleDefinition *def = (VehicleDefinition *) findGlobalRecordByKey( atoi( argv[ 0 ] ) );
   if( !def ) return false;   // stable build: no such vehicle
   Int32            i;
   SSMountTypeList  list;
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

extern float     computeHeadingFromVector( const RMat3F *transform );

// The demo recorder's per-update record: a tag byte, then the heading, turn rate, steer command
// and the two aim angles the demo reader takes back into the interpolation snapshot.
//@WRITTEN 0x004a61e4 Herc::recordDemoState
void Herc::recordDemoState()
{
   StreamIO *s = ownerPsc->recordPacketEvent( this );
   if( !s )
      return;
   UInt8 sub = 1;
   s->write( 1, &sub );
   float heading = computeHeadingFromVector( &publishedTransform );
   s->write( 4, &heading );
   float turnRate = aVelocity.z;
   s->write( 4, &turnRate );
   float steer = steerCommand;
   s->write( 4, &steer );
   float aimYaw = aimAngles.x;
   s->write( 4, &aimYaw );
   float aimPitch = aimAngles.z;
   s->write( 4, &aimPitch );
}

// The reader that pairs with recordDemoState: the five floats of the record, then the update latch.
//@ 0x004a62a4
void Herc::readDemoState( StreamIO *stream )
{
   float *dest;
   dest = &snapshotHeading;  stream->read( 4, dest );
   dest = &snapshotTurnRate;  stream->read( 4, dest );
   dest = &snapshotSteer;  stream->read( 4, dest );
   dest = &snapshotAimYaw;  stream->read( 4, dest );
   dest = &snapshotAimPitch;  stream->read( 4, dest );
   trackedUpdatePending = 1;
}
