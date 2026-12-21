//
// ssVehicleState.inl -- Vehicle::packVehicleState / unpackVehicleState: the control stream's per-packet
// vehicle state, the owning client's to the server.
//
// The studio moved the pair between releases: 1.003 has them in the vehicle module after
// terrainNormalAt, 1.004 in the vehicle net module after its new component and definition codec
// (0x004836e8 and 0x00483b98, right after Vehicle::unpackHardPointAimLimits and before
// Vehicle's getClass; both call the net module's own copies of the header statics).  The
// text is kept once, here, and included where each build has it: by ssVehicleModule.cpp in the
// 1.003 build and by ssVehicleNet.cpp in the 1.004 build.  The headers below are the ones the pair
// needs that the net module does not include; the vehicle module includes them all already.
//
#include <ssAngles.h>
#include <ssCampaignSquadState.h>
#include <ssSubsystemStateFlags.h>
#include <triggerCommand.h>
#include "FearPlayerPSC.h"
#include <ssOnAddInit.h>
#include <ssAiManeuver.h>             // computeHeadingFromVector

static inline Int32 packQ16Angle( float angle )
{
   float u = (float) ( ( angle + M_PI ) * ( 1.0L / ( 2.0L * M_PI ) ) );
   return (Int32) ( ( u > 1.0f ? u - (float) ( (Int32) u )
                              : u < -1.0f ? u - (float) ( (Int32) u - 1 ) : u ) * 65534.0f + 0.5f );
}

// Vehicle::packVehicleState (a virtual; Herc and Flyer override it and call this first).
//@WRITTEN 0x0047780c Vehicle::packVehicleState
//@1004 0x004836e8
void Vehicle::packVehicleState( BitStream *bs )
{
   Vehicle *const co = this;
   bs->writeFlag( co->commandFlags.test( 0x20 ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_CLOAK_REQUESTED ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_REACTOR_REQUESTED ) );
   bs->writeFlag( co->commandFlags.test( 0x2000 ) );
   bs->writeFlag( co->commandFlags.test( 0x4000 ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_CAPACITOR_ON ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_TURBINE_BOOST_ON ) );
   bs->writeFlag( co->commandFlags.test( SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST ) );
   // the sensor's mode == 0 -- Sensor::getMode.
   bs->writeFlag( co->sensorRecord.getMode() == 0 );
   bs->writeFlag( ssEcmEnabledAndPositive( &co->ecmRecord ) );
   bs->writeFlag( ssThermalEnabledAndPositive( &co->thermalRecord ) );
   bs->writeFlag( co->commandFlags.test( 0x8000 ) );
   // the scan-armed state bit AND the current time is past a deadline member.
   bs->writeFlag( ( co->commandFlags.test( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE ) && (float) co->getManager()->getCurrentTime() > co->missileLockDeadline )
                  );
   // five one-shots cleared once sent, in this order.
   co->commandFlags.clear( SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON );
   co->commandFlags.clear( SS_VEHICLE_COMMAND_CAPACITOR_ON );
   co->commandFlags.clear( 0x8000 );
   co->commandFlags.clear( SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST );
   co->commandFlags.clear( SS_VEHICLE_COMMAND_TURBINE_BOOST_ON );

   // the one-shot pair, two raw dwords through the stream's write.
#ifdef __clang__
   // Clang only (port/notes/join_drop.md): no constructor writes navMarkerPending, so the
   // first pack after a spawn can read a leftover byte (measured: 2).  1.004 tests the raw byte for
   // both the flag and the floats (0x4838c6 test dl,dl); clang takes a bool as 0 or 1 and tested
   // `== 1` for the floats, so the flag went out set without the two floats and the stock server
   // dropped the client (BAD_PACKET_RECEIVED).  Read the byte as 1.004 does.
   const bool navPending = *reinterpret_cast<const volatile UInt8 *>( &co->navMarkerPending ) != 0;
   bs->writeFlag( navPending );
   if( navPending )
#else
   bs->writeFlag( co->navMarkerPending );
   if( co->navMarkerPending )
#endif
#line 61
   {
      float w0 = co->navMarkerAt.x;
      bs->write( 4, &w0 );
      float w1 = co->navMarkerAt.y;
      bs->write( 4, &w1 );
   }
   co->navMarkerPending = false;

   // the weapon array's fire-mask byte != 0, read before the pack clears it.
   const bool commandPending = co->weaponArray->fireRequestMask != 0;
   // recording && the fire mask -> sendWeaponGroupSelection.
   if( co->demoRecordingActive && co->weaponArray->fireRequestMask )
      co->sendWeaponGroupSelection();
   co->weaponArray->packAndClearPendingCommand( bs );

   // the target delta (ssPscWriteTargetDelta, inline here as in the original body).
   if( bs->writeFlag( co->trackedTarget != co->quantState.sentTarget || commandPending ) )
   {
      co->quantState.sentTarget = co->trackedTarget;
      if( bs->writeFlag( co->trackedTarget != 0 ) )
      {
         Int32 netIndex = static_cast<SimNetObject *>( co->trackedTarget )->getNetIndex();
         bs->writeInt( netIndex, 10 );
      }
   }

   // axis A = Q6( getAndResetElapsed( the axis timer ) * the axis rate ), the
   // (x + 1) * 0.5 stored to a float before the * 62 + 0.5.
   {
      float u = ( ssAxisSample( co->controlAxes[ 1 ] ) * co->throttleScale + 1.0f ) * 0.5f;
      Int32 code = (Int32) ( u * 62.0f + 0.5f );
      bs->writeInt( code, 6 );
   }
   // heading = computeHeadingFromVector( &publishedTransform ), Q16.
   bs->writeInt( packQ16Angle( computeHeadingFromVector( &co->publishedTransform ) ), 16 );
   // pitch = the aim pitch, Q16.
   {
      float u = (float) ( ( co->aVelocity.z + M_PI ) * ( 1.0L / ( 2.0L * M_PI ) ) );
      bs->writeInt( (Int32) ( ( u > 1.0f ? u - (float) ( (Int32) u )
                                         : u < -1.0f ? u - (float) ( (Int32) u - 1 ) : u ) * 65534.0f + 0.5f ), 16 );
   }
   // axis B = Q6( the sent steer value ).
   bs->writeInt( (Int32) ( ( ( 1.0f + co->steerCommand ) * 0.5f ) * 62.0f + 0.5f ), 6 );
   // the shield record's flag bytes, bits1 4 and bits2 5, both calls.
   {
      SSPvsFlagBuf buf;
      co->shieldRecord.packSubsystemStateFlags( &buf, 4, 0, 5 );
      buf.packSubsystemStateFlags( bs, 4, 0, 5 );
   }
}

// Callees of Vehicle::unpackVehicleState placed elsewhere, spelled as their definitions spell them.
class TimedTransition;
class  ESNavMarker;
extern void  esPlaceNavMarker( Vehicle *vehicle, bool attachToSet, bool useGivenZ, Point2F at );
extern const char * __cdecl callVehicleScript( SimObject *obj, Int32 argc, char **fn, ... );

static inline bool subsysOn( SSTurbineBoostRecord *rec )
{
   return rec->turbineBoostLevelOverDef() > 0.5f && rec->damageEntry->queued == 0;
}

// Vehicle::unpackVehicleState -- the server's reader of packVehicleState
// in the original order.  The target arm reads the ghost manager as the original does:
// ownerPsc -> its stream -> the stream's GhostManager.
// The constants are 0.5f, 1/62, 2.0f, 1.0f, 1/65534, 2pi and pi.
//@WRITTEN 0x00477cbc Vehicle::unpackVehicleState
//@1004 0x00483b98
void Vehicle::unpackVehicleState( BitStream *bs )
{
   // the fourteen flags of packVehicleState, into the received bits.
   commandFlags.set( 0x20, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_CLOAK_REQUESTED, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED, bs->readFlag() );
   vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, bs->readFlag() );
   vehicleStateFlags.set( SS_VEHICLE_STATE_SELECTION_TRACKED, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_CAPACITOR_ON, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_TURBINE_BOOST_ON, bs->readFlag() );
   commandFlags.set( SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST, bs->readFlag() );
   commandFlags.set( 0x40000, bs->readFlag() );
   ecmRecord.setEcmEnabledState( bs->readFlag(), &reactorState );
   thermalRecord.setThermalEnabledState( bs->readFlag(), &reactorState );
   commandFlags.set( 0x8000, bs->readFlag() );
   const bool scan = bs->readFlag();

   // the one-shot pair, two raw dwords through the stream's read.
   navMarkerPending = bs->readFlag();
   if( navMarkerPending )
   {
      bs->read( &navMarkerAt.x );
      bs->read( &navMarkerAt.y );
   }

   // one status bit against another -> latch, script.
   if( commandFlags.test( 0x40000 ) != statusFlags.test( 0x800 ) )
   {
      statusFlags.set( 0x800, commandFlags.test( 0x40000 ) );
      if( gCampaignRoster.saveGameLoaded != 0 )
         callVehicleScript( this, 3, &scriptOnAction, "UseActiveRadar",
                              commandFlags.test( 0x40000 ) ? "true" : "false" );
   }

   // the two subsystem status recomputes.
   if( commandFlags.test( SS_VEHICLE_COMMAND_SHIELD_CAPACITOR_ON ) && shieldCapacitorRecord.typeRow != 0 )
      computeSecondarySubsystemStatus();
   if( commandFlags.test( SS_VEHICLE_COMMAND_CAPACITOR_ON ) && capacitorRecord.typeRow != 0 )
      computeSubsystemStatusCode();

   // the turbine-boost subsystem.
   if( commandFlags.test( SS_VEHICLE_COMMAND_TURBINE_BOOST_ON ) && turbineBoostRecord.typeRow != 0 )
   {
      if( subsysOn( &turbineBoostRecord ) )
         turbineBoostRecord.setActiveGuarded( true );
      else
         createGhostRefRecord( ( mountState.mountedTypeBytes[ 2 ] & 0x01 ) != 0 ? 0xf : 0x10 );
   }

   if( turbineBoostRecord.boostActive )
   {
      commandFlags.set( SS_VEHICLE_COMMAND_REACTOR_REQUESTED, true );
      commandFlags.set( 0x20, false );                         // the operator form: its own frame slot for the receiver
   }

   // the cloak state, against the cloak status bit.
   const bool cloak = commandFlags.test( SS_VEHICLE_COMMAND_CLOAK_REQUESTED ) && ( mountState.mountedTypeBytes[ 0 ] & 0x40 ) != 0
                   && !cloakRecord.isDisabled();
   if( (bool) statusFlags.test( SS_VEHICLE_STATUS_CLOAKED ) != cloak )            // both sides normalised to bool, compared as bytes
   {
      if( gCampaignRoster.saveGameLoaded != 0 )
         callVehicleScript( this, 3, &scriptOnAction, "Cloak",
                              cloak ? "true" : "false" );
      setEffectFlagAndPlay( cloak );
   }

   // the fire request, into the WeaponArray.
   weaponArray->readStateBitsAndFlag( bs );

   // the target arm (ssPscReadTargetArm / ssPscApplyTargetArm above).
   if( bs->readFlag() )
   {
      if( bs->readFlag() )
      {
         const Int32 id = bs->readInt( 10 );
         SimNetObject *const t = ownerPsc->getOwner()->getGhostManager()->resolveGhostParent( id );
         if( t == 0 || t->isRemoved() )
            setTrackedTarget( 0 );
         else
            setTrackedTarget( (SimObject *) t );
      }
      else
         setTrackedTarget( 0 );
   }

   // axis A -> a quarter-second transition, then the throttle command.
   const Int32 q = bs->readInt( 6 );
   controlAxes[ 1 ]->start( (float) ( (long double) q * ( 1.0L / 62.0L ) * 2.0f - 1.0f ),
                           0.25f );
   TimedTransition *const a = controlAxes[ 1 ];
   throttleCommand = ssAxisSample( a ) * a->sampleScale;

   // heading, pitch, axis B -- all three read before any is applied.
   float heading;
   Int32 hq = bs->readInt( 16 );
   heading = (float) ( (double) ( (long double) hq * ( 1.0L / 65534.0L ) ) * SS_TWO_PI - M_PI );
   float pitch;
   Int32 pq = bs->readInt( 16 );
   pitch = (float) ( (double) ( (long double) pq * ( 1.0L / 65534.0L ) ) * SS_TWO_PI - M_PI );
   float axisB;
   Int32 bq = bs->readInt( 6 );
   axisB = (float) ( (long double) bq * ( 1.0L / 62.0L ) * 2.0f - 1.0f );

   // applied only when the task owner has no hold field (it is
   // dereferenced unconditionally: the server allocates it for every vehicle).
   // taskHeld: kept as a named bool, as the r300t reading had it
   if( !taskController->hasTask() )
   {
#if STARSIEGE_VERSION >= 1004
      // 1.004 computes the vehicle's turn rate here (the definition's base steering rate times the
      // subsystems' steering rate) and stores it to a stack slot nothing reads.
      float turnRate = vehicleDefinition->steeringRateBase * subsystemRates.steeringRate;
#endif
      setPosition( TMat3F( EulerF( 0.0f, 0.0f, heading ), publishedTransform.p ), true );          // the by-value matrix is the argument: makeMatrix, flags |= 2, SimMovement::setPosition
      aVelocity.z = pitch;
      steerCommand = axisB;
      steerCommandRate = 0.0f;
   }

   // the shield record's flag bytes, bits1 4 and bits2 5.
   {
      SSPvsFlagBuf buf;
      buf.unpackSubsystemStateFlags( bs, 4, 0, 5 );
      if( buf.b[ 2 ] != 0 || buf.b[ 3 ] != 0 || buf.b[ 0 ] != shieldRecord.enabled )
         setMaskBits( NetMaskShield );
      shieldRecord.applySubsystemStateFlags( &buf, 4, 0, 5 );
   }

   // the reactor bit against its latch.
   if( commandFlags.test( SS_VEHICLE_COMMAND_REACTOR_REQUESTED ) != statusFlags.test( 0x40 ) )
   {
      setMaskBits( NetMaskReactorCharge );
      if( !commandFlags.test( SS_VEHICLE_COMMAND_REACTOR_REQUESTED ) )
      {
         vehicleStateFlags.set( 0x8, statusFlags.test( 0x10 ) );
         statusFlags.set( 0x10 );
      }
      else
         statusFlags.set( 0x10, vehicleStateFlags.test( 0x8 ) );
   }
   else if( commandFlags.test( SS_VEHICLE_COMMAND_REACTOR_REQUESTED )
            && commandFlags.test( 0x20 ) != statusFlags.test( 0x10 ) )
   {
      setMaskBits( NetMaskReactorCharge );
      statusFlags.set( 0x10, commandFlags.test( 0x20 ) );
   }
   setReactorLatch( commandFlags.test( SS_VEHICLE_COMMAND_REACTOR_REQUESTED ) );

   // a ScanEvent (0x469) at the tracked target.
   if( commandFlags.test( 0x8000 ) && trackedTarget != 0 )
   {
      // The manager, the source and the tracked target are all read before the event is allocated and
      // kept across the allocation, then the event is posted to the target's id
      // (address.set( id ), then the manager's postCurrentEvent( event )).
      ScanEvent::post( getManager(), this, trackedTarget );   // address.set(id) then
   }

   // the nav marker at the received coordinates.
   if( commandFlags.test( SS_VEHICLE_COMMAND_NAV_MARKER_REQUEST ) )
   {
      esPlaceNavMarker( this,
                        true,
                        !navMarkerPending,
                        navMarkerAt );
      navMarkerPending = false;
   }

   // the scan flag against its state bit -> latch and script.
   {
      const bool was = commandFlags.test( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE );
      if( ( ( scan && !was ) || ( !scan && was ) )
          && ( !scan || ( scan && trackedTarget != 0 ) ) )
      {
         commandFlags.set( SS_VEHICLE_COMMAND_LOCK_WARNING_TONE, scan );
         if( scan )
         {
            char idText[ 8 ];                                // after the set's bool temporary
            itoa( trackedTarget->getId(), idText, 10 );
            callVehicleScript( this, 3, &scriptOnSpot, idString,
                                 idText );
         }
         else
            callVehicleScript( this, 3, &scriptOnSpot, idString,
                                 "" );
      }
   }
}
