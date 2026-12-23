//
// ssVehicleNet.cpp -- Vehicle::packUpdate / unpackUpdate and the control-axis codec, then Vehicle's
// persistence: the tagged-class registration and the read / write pair.  One unit: in 1.004 the
// string pool holds unpackVehicleState's literals between the header literals and
// TaggedClass::dump's format, after the registration's statics.
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <herc.h>
#include <weaponArray.h>
#include <grdFile.h>
#include <simGame.h>
#include <ssExplode.h>
#include <netGhostManager.h>
#include <ssVehiclePack.h>
#include <ssPartDestruction.h>
#include <ssHudManager.h>
#include <streamio.h>
#include <string.h>
#include <ssShapeInstance.h>
#include <ssVehicleDefClasses.h>
#include <ssAiManeuver.h>

// Original component-loss caller role; the sample's content name is unknown.
#define SS_GHOST_COMPONENT_LOSS_SOUND_ID 0x000706f4UL
// Original shield-loss caller role; the sample's content name is unknown.
#define SS_GHOST_SHIELD_LOSS_SOUND_ID 0x000706ebUL


#include <campaignState.h>

// Nested readers of the ghost record, defined in ssVehicleGhost.cpp.

// _ftol: Borland's __ftol truncates toward zero; the cast emits the same call.
static inline Int32 sFtol( long double v ) { return (Int32) v; }


// Writes the three impactDirection components as sign flags, per axis one flag or two, the second
// inside the first: flag 1 is fabs(v) >= 0.5f; when it is set, flag 2 is v > 0.0f on the raw
// signed value. The thresholds differ (>= against >), so reading it as one threshold applied
// twice would make every deflected axis arrive positive. A NaN axis writes a clear magnitude flag
// and no sign bit. Three bits when no axis is deflected, six when all three are.
//@WRITTEN 0x00480810 Vehicle::packAxisSignFlags
void Vehicle::packAxisSignFlags( BitStream *bs )
{
   if( bs->writeFlag( fabs( impactDirection.x ) >= 0.5f ) )
      bs->writeFlag( impactDirection.x > 0.0f );
   if( bs->writeFlag( fabs( impactDirection.y ) >= 0.5f ) )
      bs->writeFlag( impactDirection.y > 0.0f );
   if( bs->writeFlag( fabs( impactDirection.z ) >= 0.5f ) )
      bs->writeFlag( impactDirection.z > 0.0f );
}


// The reader of packAxisSignFlags: clears the three impactDirection components, then per axis an
// outer flag and, inside it, a sign flag; at most six bits, a clear outer flag costing one. The
// axis is ternary on the wire (-1.0f, 0.0f or +1.0f): a deflection under half becomes zero on the
// far side, which is why the writer's threshold is a constant.
//@WRITTEN 0x00480900 Vehicle::unpackImpulseOrClear
void Vehicle::unpackImpulseOrClear( BitStream *bs )
{
   Point3F *direction = &impactDirection;
   direction->x = 0.0f;
   direction->y = 0.0f;
   direction->z = 0.0f;
   if( bs->readFlag() )
      impactDirection.x = bs->readFlag() ? 1 : -1;
   if( bs->readFlag() )
      impactDirection.y = bs->readFlag() ? 1 : -1;
   if( bs->readFlag() )
      impactDirection.z = bs->readFlag() ? 1 : -1;
}


//@WRITTEN 0x00480abc Vehicle::packUpdate
DWORD Vehicle::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *bs )
{
   UInt32 ret = 0;

   // Bit 1 of the vehicle state flags = ( the receiving client owns this vehicle ), then bit 2 =
   // bit 1. The rest of the record branches on bit 2.
   {
      vehicleStateFlags.set( 2, (Int32) gm->getOwner()->getId() == ownerClientId );
      vehicleStateFlags.set( 4, testGhostBit( 2 ) );
   }

   if( mask & NetMaskInitial )
   {
      bs->writeFlag( testGhostBit( 4 ) );
      bs->writeFlag( isCampaignSquadMate );
      bs->write( 4, &ownerClientId );
      bs->write( 4, &definitionId );

      mask &= ~NetMaskCommon;
      mask &= ~NetMaskDamageState;
      mask &= ~NetMaskRegionStates;
      mask &= ~NetMaskRegionDrain;
      mask &= ~NetMaskMountState;
      mask &= ~NetMaskPartDamage;
      mask &= ~NetMaskShield;
      mask &= ~NetMaskTargetAndMode;
      mask &= ~NetMaskMountFlag0;
      mask &= ~NetMaskMountFlag1;
      mask &= ~NetMaskMountFlag2;
      mask &= ~NetMaskMountFlag3;
      mask &= ~NetMaskMountFlag4;
      mask &= ~NetMaskMountFlag5;
      mask &= ~NetMaskMountFlag6;
      mask &= ~NetMaskMountFlag7;
      mask &= ~NetMaskAnimationThreads;
      ret |= NetMaskCommon;
      ret |= NetMaskDamageState;
      ret |= NetMaskRegionStates;
      ret |= NetMaskMountState;
      ret |= NetMaskAnimationThreads;
      if( testGhostBit( 4 ) )
      {
         ret |= NetMaskPartDamage;
         ret |= NetMaskShield;
      }

#if STARSIEGE_VERSION >= 1004
      // A game of 1.004 or later gets each code with its component row.
      if( gm->getRemoteVersion() >= 4 )
         packMountables( gm->getRemoteVersion(), bs );
      else
#endif
      for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
         bs->writeInt( mountState.mountPointSlots[ i ].code, 10 );

      const Int32 slots = weaponArray->mounts.size();
      bs->writeInt( slots, 4 );
      for( Int32 i = 0; i < slots; i++ )
      {
         // The array is re-read each time and the three groups are written out, not looped.
         const Weapon *item = weaponArray->itemAt( i );
         if( item )
         {
            bs->writeFlag( weaponArray->getWeaponGroup( 0 )->getSlot( i ) );
            bs->writeFlag( weaponArray->getWeaponGroup( 1 )->getSlot( i ) );
            bs->writeFlag( weaponArray->getWeaponGroup( 2 )->getSlot( i ) );
         }
         else
            bs->writeInt( 0, 3 );
      }

      // The name block: the selected campaign pilot's name, length-prefixed with a raw dword.
      CampaignState *pilot = pilotRecord;
      if( pilot && pilot->name )
      {
         Int32 len = (Int32) strlen( pilot->name );
         bs->write( len );
         if( len > 0 )
            bs->write( len, pilotRecord->name );
      }
      else
      {
         bs->write( (Int32) 0 );
      }

      // The destroyed region codes in [lo, lo + n - 1], collected from the Damage into an
      // unbounded Vector<int> (block size 5), then the run. The base is re-read for each write.
      // Reader: the create tail of unpackUpdate.
      Vector<int> codes( 5 );
      esDamageRecord.collectEntriesInCodeRange( firstDamageRegion,
                                                firstDamageRegion + damageRegionCount - 1, &codes );
      if( bs->writeFlag( codes.size() != 0 ) )
      {
         bs->writeInt( codes.size(), 5 );
         bs->writeInt( firstDamageRegion, 7 );
         for( Int32 i = 0; i < codes.size(); i++ )
            bs->writeInt( codes[ i ] - firstDamageRegion, 5 );
      }
#if STARSIEGE_VERSION >= 1004
      // The definition's mass and movement columns, and the hard points' aim limits: the client
      // takes the server's.  Reader: the create arm of unpackUpdate.
      if( gm->getRemoteVersion() >= 4 )
      {
         // Each column goes through one integer local (the argument is that variable, not the
         // conversion: the bit count is loaded before it).
         Int32 value;
         value = vehicleDefinition->mass;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->maxMass;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->combatValue;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->techLevel;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->rcs * 1000.0f;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->maxPosAcceleration;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->maxNegAcceleration;
         bs->writeSignedInt( value, 16 );
         value = vehicleDefinition->minSpeed;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->maxSpeed;
         bs->writeInt( value, 16 );
         value = vehicleDefinition->maxReverseSpeed;
         bs->writeSignedInt( value, 16 );
         value = vehicleDefinition->minYawVelocity * 10000.0f;
         bs->writeInt( value, 32 );
         value = vehicleDefinition->steeringRateBase * 10000.0f;
         bs->writeInt( value, 32 );
         value = vehicleDefinition->steeringRateSlope * 10000.0f;
         bs->writeInt( value, 32 );
         weaponArray->packHardPointAimLimits( gm->getRemoteVersion(), bs );
      }
#endif
   }
   else
   {
      bs->writeFlag( testStatusFlag( 0x10 ) );
      bs->writeFlag( testStatusFlag( 0x20 ) );
      bs->writeFlag( testStatusFlag( 0x02 ) );
   }

   // Common part.
   if( bs->writeFlag( ( mask & NetMaskCommon ) != 0 ) )
   {
      bs->writeInt( team, 4 );
      // A name follows when a skin name is set or the shape instance has a texture the skin
      // replaced; the name is then the skin's, or else the wildcard-matched texture name copied
      // into a stack buffer.
      ESShapeInstance *shape;                                             // loaded only when the skin name is clear
      if( bs->writeFlag( skinName != 0 || ( ( shape = esShapeInstance ) != 0 && shape->shapeHasTextureOverride() ) ) )
      {
         if( skinName )
            bs->writeString( skinName );
         else
         {
            char wildcardName[ 256 ];
            esShapeInstance->shapeCopyWildcardTextureName( wildcardName );
            bs->writeString( wildcardName );
         }
      }
   }

   bs->writeFlag( testStatusFlag( 0x800 ) );
   bs->writeFlag( testStatusFlag( 0x40 ) );
   if( bs->writeFlag( ( mask & ( NetMaskMountState | NetMaskPartDamage ) ) != 0 ) )
      weaponArray->packMountStateBytes( bs );

   if( testGhostBit( 4 ) )
   {
      // A flag( mask & NetMaskReactorCharge ), then 7 bits of ( Int32 )( level * 126.0f + 0.5f ).
      reactorState.packChargeLevelIfFlagged( gm, mask, bs );
      if( bs->writeFlag( ( mask & NetMaskDamageState ) != 0 ) )
         esDamageRecord.packObjectState( bs );
      if( bs->writeFlag( ( mask & NetMaskPartDamage ) != 0 ) )
         weaponArray->packPartDamageValues( bs );
      if( bs->writeFlag( ( mask & NetMaskAxisSigns ) != 0 ) )
         packAxisSignFlags( bs );
      if( bs->writeFlag( ( mask & NetMaskTargetAndMode ) != 0 ) )
         packTargetIdAndMode( bs );
      if( mask & NetMaskShield )
      {
         // The three latches (dirty, blendValid, clampDirty, in that order) are set from one value.
         SSShieldRecord *rec = &shieldRecord;
         UInt8 on = 1;
         rec->dirty = on;
         rec->blendValid = on;
         rec->clampDirty = on;
      }
      if( ( mountState.mountedTypeBytes[ 1 ] & 0x20 ) || ( mask & NetMaskInitial ) )
         shieldRecord.packOptionalQuantizedFields( bs, 4, 7, 5 );
      else
         shieldRecord.packOptionalQuantizedFields( bs, 0, 7, 0 );
      bs->writeFlag( (bool &) turbineBoostRecord.boostActive );
      bs->writeFloat( controlInputScale, 3 );
      // packWeaponGroups writes to the demo recorder's stream, never this one.
      if( demoRecordingActive )
         packWeaponGroups();
   }
   else
   {
      bs->writeFlag( ssEcmEnabledAndPositive( &ecmRecord ) );
      bs->writeFlag( ssThermalEnabledAndPositive( &thermalRecord ) );
      bs->writeFlag( shieldRecord.fraction() > 0.4f );
      const bool drain = ( ( mask & NetMaskRegionStates ) && touchListHasType( (Int32) gm->getOwner()->getId() ) ) ||
                         ( mask & NetMaskRegionDrain ) != 0;
      if( bs->writeFlag( drain ) )
         esDamageRecord.packMountDrainTotal( bs );
      if( bs->writeFlag( ( mask & NetMaskMountFlags ) != 0 ) )
         for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
            bs->writeFlag( ( mask & ( (UInt32) NetMaskMountFlag0 << i ) ) != 0 );
   }

   // Both arms join here.
   if( bs->writeFlag( getType() & 0x4000000 ) )
   {
      Int32 typeField = ( type.mask() >> 27 ) & 3;
      bs->writeInt( typeField, 2 );
   }

   if( bs->writeFlag( destructionState != 0 ) )
      if( bs->writeFlag( destructionRegionId >= 0 ) )
      {
         bs->writeInt( destructionRegionId - firstDamageRegion, 5 );
         // Unrolled: three impulse components (10 bits, scale 0.1f), then three point components
         // (8 bits, scale 10.0f).
         bs->writeSignedInt( sFtol( (long double) destructionImpulse.x * SS_DESTRUCTION_IMPULSE_ENCODE_SCALE ), SS_DESTRUCTION_IMPULSE_WIRE_BITS );
         bs->writeSignedInt( sFtol( (long double) destructionImpulse.y * SS_DESTRUCTION_IMPULSE_ENCODE_SCALE ), SS_DESTRUCTION_IMPULSE_WIRE_BITS );
         bs->writeSignedInt( sFtol( (long double) destructionImpulse.z * SS_DESTRUCTION_IMPULSE_ENCODE_SCALE ), SS_DESTRUCTION_IMPULSE_WIRE_BITS );
         bs->writeSignedInt( sFtol( (long double) destructionImpulsePoint.x * SS_DESTRUCTION_POINT_ENCODE_SCALE ), SS_DESTRUCTION_POINT_WIRE_BITS );
         bs->writeSignedInt( sFtol( (long double) destructionImpulsePoint.y * SS_DESTRUCTION_POINT_ENCODE_SCALE ), SS_DESTRUCTION_POINT_WIRE_BITS );
         bs->writeSignedInt( sFtol( (long double) destructionImpulsePoint.z * SS_DESTRUCTION_POINT_ENCODE_SCALE ), SS_DESTRUCTION_POINT_WIRE_BITS );
         bs->writeFlag( testGhostBit( 0x800 ) );
      }

   if( bs->writeFlag( ( mask & NetMaskAnimationThreads ) != 0 ) )
   {
      bs->writeInt( animationThreads.size(), 4 );
      for( Int32 i = 0; i < animationThreads.size(); i++ )
      {
         bs->writeInt( animationThreads[ i ].seq, 4 );
         bs->writeFlag( animationThreads[ i ].thread->getTimeScale() > 0.0f );
      }
   }
   return ret;
}

// The record has two wire shapes and nothing on the wire says which is coming: a vehicle with no
// manager yet reads a create (the full state, then the common tail), one with a manager reads an
// update (a three-flag prologue, then the common tail). Always taking the create path would
// consume fields an update never sent and break on the second update of every vehicle.
// The two shield/component sounds are Sfx::Manager::Play; a hand-expanded find/play put the
// lookup's temporaries in each other's slots. One uninitialised, never-used `bool` after the
// reactor-bit store gives 1.003's frame its unreferenced byte above set()'s parameter (an
// initialised copy is stored; no other form gives the byte). 1.004 has no such local: its
// record is one of the 127 the register table holds, and without it one more temporary of
// the update arm gets an entry, which is what homes &statusFlags for the bit-11 store there.
//@WRITTEN 0x00481368 Vehicle::unpackUpdate
void Vehicle::unpackUpdate( Net::GhostManager *gm, BitStream *bs )
{
   if( manager == 0 )
   {
      // Create.
      vehicleStateFlags.set( SS_VEHICLE_STATE_LOCALLY_OWNED, bs->readFlag() );
                                                         // bit, and one of its tests selects a
                                                         // whole encoding
      bool squadMate = bs->readFlag();
      isCampaignSquadMate = squadMate;

      bs->read( sizeof( ownerClientId ), &ownerClientId );
      bs->read( sizeof( definitionId ), &definitionId );
      // stable build: a definition id this client does not hold is an invalid packet (the mount count below and the
      // vehicle's setup read the definition with no NULL test)
      if( !ssVehicleDefRecord( definitionId ) )
      {
         Net::setLastError( "Invalid packet." );
         return;
      }
#line 350

      Int32 mount;
#if STARSIEGE_VERSION >= 1004
      // A server of 1.004 or later sends each code with its component row.
      if( gm->getRemoteVersion() >= 4 )
         unpackMountables( gm->getRemoteVersion(), bs );
      else
      {
#endif
      // The run's length comes from the original data: the vehicle definition's mount-point count.
      // The wire format is not self-describing, so a reader holding a different definition table
      // reads a different number of fields. The record is not tested for null.
      const Int32 nMounts = ssVehicleDefRecord( definitionId )->mountPointDefinitions.size();
      // The mount codes are stored (10 bits each): the client ghost's registration runs on the
      // server's loadout. The array holds 12 words and the loop has no bound.
      for( mount = 0; mount < nMounts; mount++ )
         mountState.mountCodes[ mount ] = (UInt16) bs->readInt( 10 );
#if STARSIEGE_VERSION >= 1004
      }
#endif

      const Int32 groups = bs->readInt( 4 );
      for( mount = 0; mount < groups; mount++ )
      {
         // The three groups are three statements, the group fetched before its flag is read.
         weaponArray->getWeaponGroup( 0 )->setSlot( mount, bs->readFlag() );
         weaponArray->getWeaponGroup( 1 )->setSlot( mount, bs->readFlag() );
         weaponArray->getWeaponGroup( 2 )->setSlot( mount, bs->readFlag() );
      }

      Int32 blobLen;
      bs->read( sizeof( blobLen ), &blobLen );
      if( blobLen > 0 && bs->checkBytesLeft( blobLen ) )  // stable build: a length the packet holds
      {
         createDisplayName = new char[ blobLen + 1 ];
         bs->read( blobLen, createDisplayName );
         createDisplayName[ blobLen ] = 0;
      }

      if( bs->readFlag() )
      {
         const Int32 n    = bs->readInt( 5 );
         const Int32 base = bs->readInt( 7 );
         destroyedPartCodes = new Int32[ n + 1 ];
         destroyedPartCodes[ 0 ] = n;
         for( Int32 i = 0; i < n; i++ )
            destroyedPartCodes[ i + 1 ] = bs->readInt( 5 ) + base;
      }
#if STARSIEGE_VERSION >= 1004
      // The server's definition columns and hard point aim limits (packUpdate) replace this client's.
      if( gm->getRemoteVersion() >= 4 )
      {
         Int32 value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->mass = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->maxMass = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->combatValue = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->techLevel = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->rcs = value / 1000.0f;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->maxPosAcceleration = value;
         value = bs->readSignedInt( 16 );
         ssVehicleDefRecord( definitionId )->maxNegAcceleration = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->minSpeed = value;
         value = bs->readInt( 16 );
         ssVehicleDefRecord( definitionId )->maxSpeed = value;
         value = bs->readSignedInt( 16 );
         ssVehicleDefRecord( definitionId )->maxReverseSpeed = value;
         value = bs->readInt( 32 );
         ssVehicleDefRecord( definitionId )->minYawVelocity = value / 10000.0f;
         value = bs->readInt( 32 );
         ssVehicleDefRecord( definitionId )->steeringRateBase = value / 10000.0f;
         value = bs->readInt( 32 );
         ssVehicleDefRecord( definitionId )->steeringRateSlope = value / 10000.0f;
         unpackHardPointAimLimits( gm->getRemoteVersion(), bs );
      }
#endif
   }
   else
   {
      // Update.
      statusFlags.set( 0x10, bs->readFlag() );

      setEffectFlagAndPlay( bs->readFlag() );

      setStatusFlag( 0x2, bs->readFlag() );
   }


   // Common part.
   if( bs->readFlag() )
   {
      // The team is read here, in the middle of the parent's tail, because the bit sits there on
      // the wire.
      team = (UInt8) bs->readInt( 4 );

      // stable build: bounded read.  readString writes up to 255 characters and a NUL; the name is cut to the
      // old 31 characters, so every name that fitted the old char nameBuf[32] reads as before.
      char nameBuf[ 256 ];
#line 452
      nameBuf[ 0 ] = 0;
      if( bs->readFlag() )
         bs->readString( nameBuf );
      nameBuf[ 31 ] = 0;
#line 455

      if( esShapeInstance )
      {
         esShapeInstance->buildMaterialWildcard( vehicleDefinition->tag );
         esShapeInstance->loadSkinMaterials( nameBuf, SimResource::get( manager ) );
         esShapeInstance->selectSkinMaterialsRecursive();
      }

      // The owned name is replaced even when the flag was clear: the delete, then strnew( nameBuf ).
      delete [] skinName;
      skinName = strnew( nameBuf );
   }

   // Bit 11 is replaced on both create and update.
   statusFlags.set( 1u << 11, bs->readFlag() );

   // The flag is read here, but the branch below tests the vehicle's own state bit (the one the
   // create arm stored), not this flag. The writer branches the same way, on its own state.
   const bool wireFlag = bs->readFlag();
   UInt8 shieldWasEnabled = 0;

   if( isLocallyOwned() )
   {
      // The reactor latch: the virtual setReactorLatch stores the wire flag into the status bit
      // and the latch byte. Without this call a ghost's latch byte stays whatever the constructor
      // left, and handleVehicleControlAxisEvent, which tests that byte before any speed or yaw
      // axis, ignores the ghost's own input. When the latch is still clear, the speed axis is
      // jumped to 0 with a 0.25 dead zone.
      setReactorLatch( wireFlag );
      if( !reactorState.rechargeEnabled && controlAxes[ 1 ] )
         controlAxes[ 1 ]->start( 0.0f, 0.25f );

      // One loadout, and only when the stream flag is set. The two calls are the arms of an inner
      // test on local state, which consumes nothing; both sit inside the stream flag, so the 8
      // bits are not unconditional. Vehicle::packUpdate agrees: its flag gates a single 8-bit
      // write.
      {
                  if( bs->readFlag() )
         {
            // Neither arm tests the array.
            Weapon *selected = weaponArray->getSelectedWeapon();
            if( selected )
            {
               weaponArray->unpackWeaponLoadout( bs );
               if( !weaponArray->getSelectedWeapon() )
                  weaponArray->cycleWeaponInGroup();
               if( !weaponArray->getSelectedWeapon() )
               {
                  selected = 0;
                  weaponArray->selectFirstAvailableWeapon();
               }
            }
            else
               weaponArray->unpackWeaponLoadout( bs );
         }
      }

      reactorState.unpackOptionalIntField( gm, bs, manager == 0 );

      if( bs->readFlag() )
      {
         // The same latch initSpawnedVehicle sets; stored before the table is read.
         latchedFlagByte = 1;

         esDamageRecord.unpackObjectState( bs );

         // The walk is called with a null event; the test is on its result (the destroyed-entry
         // queue is not empty), not on a stream flag.
         if( areaRunPartDestructionWalk( 0 ) )
         {
            // No null test on the manager (a create record has none).
            SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>( manager->findObject( HudManagerId ) );
            if( hud )
               SimGui::refreshHudElementsInGroup( hud, 6 );
         }
      }

      {
                  if( bs->readFlag() )
            weaponArray->unpackPartDamageValues( bs );
      }

      {
                  // The axis-sign section, the reader half of packAxisSignFlags.
         if( bs->readFlag() )
            unpackImpulseOrClear( bs );
      }

      {
                  // The target-id section, whose writer gates packTargetIdAndMode; the two reader
         // sections sit in the writer's order.
         if( bs->readFlag() )
         {
            unpackFlaggedIntField( bs );
         }
      }

      // Width zero means absent. The reader takes the wide form (4,5,7) when the mounted-type
      // byte has bit 0x20 set or there is no manager, else (0,0,7); the writer tests the same
      // byte first. So an update can carry the wide form. The byte is filled from the loadout
      // slots' type bits during the ghost's registration, before its first update.
      shieldWasEnabled = shieldRecord.enabled;

      if( ( mountState.mountedTypeBytes[ 1 ] & 0x20 ) || manager == 0 )
         shieldRecord.unpackOptionalQuantizedFieldsToShield( bs, 4, 7, 5 );
      else
         shieldRecord.unpackOptionalQuantizedFieldsToShield( bs, 0, 7, 0 );

      // A flag passed straight to a setter, never tested itself.
      const bool oldBoostActive = turbineBoostRecord.boostActive;
      turbineBoostRecord.setActiveGuarded( bs->readFlag() );
      if( turbineBoostRecord.boostActive != oldBoostActive && manager )
      {
         if( turbineBoostRecord.boostActive )
         {
            if( mountState.mountedTypeBytes[ 2 ] & 0x04 )
               Sfx::Manager::Play( manager, IDSFX_ROCKET_BOOST_ON );
            else if( mountState.mountedTypeBytes[ 2 ] & 0x01 )
               Sfx::Manager::Play( manager, IDSFX_TURBINE_BOOST_ON );
         }
         commandFlags.set( SS_VEHICLE_COMMAND_TURBINE_BOOST_ON, turbineBoostRecord.boostActive );
      }

      // The true arm ends here: it reads this float and skips the else arm below.
      controlInputScale = bs->readFloat( 3 );
   }
   else
   {
      // The else arm. The reactor bit is stored without the latch byte: the true arm calls
      // setReactorLatch, which also writes the byte, while this arm writes only the bit, so the
      // two can disagree on a record whose state bit is clear. As in the original.
      statusFlags.set( 0x40, wireFlag );
#if STARSIEGE_VERSION < 1004
      bool unusedFlag;                     // never used: 1.003's frame has an unreferenced byte here, above set()'s parameter
#endif

      if( bs->readFlag() )
         weaponArray->unpackWeaponLoadout( bs );

      // Read, handed to a setter, never tested. These ghost setters receive a null context,
      // unlike initSpawnedVehicle's calls.
      ecmRecord.setEcmEnabledState( bs->readFlag(), 0 );
      thermalRecord.setThermalEnabledState( bs->readFlag(), 0 );

      // The flag does not gate the call; it selects the argument, 1.0f or 0.0f.
      shieldRecord.recordClampToLimit( bs->readFlag() ? 1.0f : 0.0f );

      if( bs->readFlag() )
      {
         // The width is the Damage object's field doubled, taken from the object rather than the
         // wire, so it is only right if this client's Damage object holds what the server's does.
         esDamageRecord.unpackVariableWidthIndex( bs );
         latchedFlagByte = 1;
      }

      // A counted run: a gate flag, then one bit per weapon slot (the slot count is re-read each
      // pass), as the writer does with the same bound. The ghost section has no length prefix, so
      // a short read here would put every later field on the wrong bit.
      if( bs->readFlag() )
      {
         UInt8 *requestMask = &weaponArray->fireRequestMask;
         for( Int32 i = 0; i < weaponArray->mounts.size(); i++ )
            if( bs->readFlag() )
               *requestMask |= (UInt8) ( 1 << i );
      }
   }


   // The flag plus two style bits (the callee's type-word mask clears bits 27 and 28 only).
   // The first call is the enabled wire arm, with its two-bit style. The second call is not another
   // read: after a false wire flag, the code tests this object's current enable bit and calls
   // disable only when that bit is set.
   const bool highlightOn = bs->readFlag();
   if( highlightOn )
   {
      setObjectHighlightMarker( true, bs->readInt( 2 ) );
   }
   else if( getType() & SS_HIGHLIGHT_ENABLED )
      setObjectHighlightMarker( false, 0 );

   if( bs->readFlag() )
   {
      if( bs->readFlag() )
      {
         // The 5-bit field is a component id relative to the damage-region window; the absolute id
         // is the first region index plus this, and it is the argument explode is called with.
         destructionRegionId = bs->readInt( 5 ) + firstDamageRegion;
         destructionImpulse.x = bs->readSignedInt( SS_DESTRUCTION_IMPULSE_WIRE_BITS ) * SS_DESTRUCTION_IMPULSE_DECODE_SCALE;
         destructionImpulse.y = bs->readSignedInt( SS_DESTRUCTION_IMPULSE_WIRE_BITS ) * SS_DESTRUCTION_IMPULSE_DECODE_SCALE;
         destructionImpulse.z = bs->readSignedInt( SS_DESTRUCTION_IMPULSE_WIRE_BITS ) * SS_DESTRUCTION_IMPULSE_DECODE_SCALE;
         destructionImpulsePoint.x = bs->readSignedInt( SS_DESTRUCTION_POINT_WIRE_BITS ) * SS_DESTRUCTION_POINT_DECODE_SCALE;
         destructionImpulsePoint.y = bs->readSignedInt( SS_DESTRUCTION_POINT_WIRE_BITS ) * SS_DESTRUCTION_POINT_DECODE_SCALE;
         destructionImpulsePoint.z = bs->readSignedInt( SS_DESTRUCTION_POINT_WIRE_BITS ) * SS_DESTRUCTION_POINT_DECODE_SCALE;
         vehicleStateFlags.set( SS_VEHICLE_STATE_COMPONENT_GONE, bs->readFlag() );

         // The only gate on explode is the manager, reloaded here after the packet reads. The
         // other tests (component gone, live, locally owned, sound lookup) guard only the sound;
         // their failures join the explosion call.
         if( manager )
         {
            if( testVehicleStateFlag( SS_VEHICLE_STATE_COMPONENT_GONE )
                && isLiveVehicle() && isLocallyOwned() )
            {
               Sfx::Manager::Play( manager, SS_GHOST_COMPONENT_LOSS_SOUND_ID );
            }
            explode( destructionRegionId );
         }
      }
      else
      {
         // The else arm reads nothing. The same manager gate, so the two arms are "explode" and
         // "shed parts" under one stream bit; the writer sends this arm for a destroyed vehicle
         // whose killing region is negative.
         if( manager )
            breakIntoPartDebris();
      }
   }

   // Reached from both arms above and from the clear outer flag: the shield has just gone from
   // enabled to disabled with its strength byte still set, on a live vehicle.
   if( manager && !ssAlreadyDestroyed() && shieldWasEnabled
       && !shieldRecord.enabled && shieldRecord.strengthHigh )
   {
      Sfx::Manager::Play( manager, SS_GHOST_SHIELD_LOSS_SOUND_ID );
   }

   // A counted run, the last thing in the record: a count (4 bits), then per entry a 4-bit
   // sequence id and a flag giving the thread's direction (+1.0f or -1.0f); 4 + n*5 bits. The
   // writer sends the same shape from the animation-thread vector. A sequence the wire lists is
   // started and one the object runs that the wire no longer lists is stopped (the Vehicle members
   // of those names at the foot of this file).
   if( bs->readFlag() )
   {
      Int32 n = bs->readInt( 4 );
      Vector<int>   wireSequences( 5 );
      Vector<bool>  wireForward( 5 );
      Int32 i;
      for( i = 0; i < n; i++ )
      {
         wireSequences.push_back( bs->readInt( 4 ) );
         wireForward.push_back( bs->readFlag() );
      }

      for( i = 0; i < n; i++ )
         playSequenceAndReplicate( wireSequences[ i ], wireForward[ i ] );

      // A thread the object runs whose sequence the wire no longer lists is stopped; the list is
      // collected first because markGhostsDirty erases from the vector this walk reads.
      Vector<int>   unlisted( 5 );
      for( i = 0; i < animationThreads.size(); i++ )
      {
         Int32 k;
         for( k = 0; k < wireSequences.size(); k++ )
            if( animationThreads[ i ].seq == wireSequences[ k ] )
               break;
         if( k == wireSequences.size() )
            unlisted.push_back( animationThreads[ i ].seq );
      }
      for( i = 0; i < unlisted.size(); i++ )
         markGhostsDirty( unlisted[ i ] );
   }
}


#if STARSIEGE_VERSION >= 1004
// 1.004: the create record's mount codes, each followed by its component row as the server has it, so
// that a client whose data differs plays by the server's.  Reader: unpackMountables.
//@1004 0x00483544
void Vehicle::packMountables( UInt32 version, BitStream *bs )
{
   for( Int32 i = 0; i < mountState.mountPointSlots.size(); i++ )
   {
      bs->writeInt( mountState.mountPointSlots[ i ].code, 10 );
      SSComponent *row = findRegistryEntryByKey( mountState.mountPointSlots[ i ].code );
      if( row )
         row->pack( version, bs );
   }
}


// The reader of packMountables: the definition's mount-point count of codes, each stored and its row
// read into this client's registry entry.
//@1004 0x004835a0
void Vehicle::unpackMountables( UInt32 version, BitStream *bs )
{
   const Int32 nMounts = ssVehicleDefRecord( definitionId )->mountPointDefinitions.size();
   for( Int32 mount = 0; mount < nMounts; mount++ )
   {
      mountState.mountCodes[ mount ] = (UInt16) bs->readInt( 10 );
      SSComponent *row = findRegistryEntryByKey( mountState.mountCodes[ mount ] );
      if( row )
         row->unpack( version, bs );
   }
}


// The reader of WeaponArray::packHardPointAimLimits: the definition's hard points take the server's
// aim limits.
//@1004 0x00483618
void Vehicle::unpackHardPointAimLimits( UInt32, BitStream *bs )
{
   VehicleDefinition *definition = ssVehicleDefRecord( definitionId );
   for( Int32 i = 0; i < definition->hardPoints.size(); i++ )
   {
      definition->hardPoints[ i ].minimumAimAngles[ 0 ] = fixedToFloat( bs->readInt( 32 ) );
      definition->hardPoints[ i ].minimumAimAngles[ 2 ] = fixedToFloat( bs->readInt( 32 ) );
      definition->hardPoints[ i ].maximumAimAngles[ 0 ] = fixedToFloat( bs->readInt( 32 ) );
      definition->hardPoints[ i ].maximumAimAngles[ 2 ] = fixedToFloat( bs->readInt( 32 ) );
   }
}


// Vehicle::packVehicleState and Vehicle::unpackVehicleState: 1.004 has them here (they call this
// unit's own copies of the header statics, ssEcmEnabledAndPositive at 0x00480e90 and ssAxisSample at
// 0x00480e80); 1.003 has them in the vehicle module.
#include "ssVehicleState.inl"

// 1.004: "$hackfix::vehicleTurnEpsilon" (registerPreferences, main.cpp).  The image has its 0.11f right
// before the registration's statics and no code that reads it; the name is ours.
float ssVehicleTurnEpsilon = 0.11f;
#endif

//---------------------------------------------------------------------------------------------
// The persistent registration, 'VEHI' (0x49484556) with the second tag 0.  The macro defines getClass and the static
// TaggedClass<Vehicle> t.  Its static initializer constructs the AbstractTaggedClass, stores the TaggedClass, the tag
// and the second tag 0, links it, then convertClassName( "Vehicle" ) on the name.  The single-tag macro is the
// a register-zeroing form.  It sits after write and ahead of read, the position of the initializer in its translation unit.
//---------------------------------------------------------------------------------------------
IMPLEMENT_PERSISTENT_TAG( Vehicle, FOURCC( 'V', 'E', 'H', 'I' ) );


//---------------------------------------------------------------------------------------------
// Vehicle::read.  The whole function.  The signature and return type are argued in the declaration comment in
// inc/ssVehicleClass.h and are not repeated here.
//
//=============================================================================================
// The mirror check -- read against Vehicle::write, item for item
//=============================================================================================
// A field `read` consumes must be a field `write` emits, in the same order and at the same width.  On the
// version-6 path -- the only version Vehicle::write can produce -- every item matches: the base (20 bytes), the
// version byte, the loadout slot's low byte (zero-extended on read), the component count (a local only, never
// stored), the component codes, the three flag bits, the team mask, the name string, the mount type list, the
// position and the heading (locals), the weapon slot count, the weapon group bytes per slot, the material present
// flag, the material name (reallocated), the AI profile, and the vehicle filename (reallocated).
//
// The differences are about the destination, not the wire; each says something the write side alone could not:
//
//   - The loadout slot's low byte is zero-extended on read, so its post-load range is 0..255 and the constructor's
//     -1 can never come back from a file.  inc/ssVehicleLoadout.h says "-1 when absent, as the original ctor leaves
//     it" -- true of the ctor, and a load cannot restore it.
//
//   - Vehicle::write takes the component count from the definition, and read takes it from the stream into a
//     local; neither half touches the slot count field.  A round trip leaves it holding whatever it held, and the
//     count that governs the codes comes from the definition on the way out and from the file on the way in.
//
//   - Vehicle::write reads the stored transform and a heading derived from its first row.  read does not store
//     either back: it reads them into locals, rebuilds a full TMat3F from EulerF( 0, 0, heading ), ORs 2 into its
//     flags word and hands it to this->processEvent as a SimObjectTransformEvent, so the transform is restored
//     through the object's own transform path and not by assignment.  The round trip is lossy: the wire carries
//     ONE angle, so pitch and roll are discarded and a vehicle saved on a slope loads back level.  That is a
//     property of the format, visible only from both halves at once.
//
//=============================================================================================
// The version ladder -- WHAT Vehicle::write cannot show, because it only ever emits 6
//=============================================================================================
//
// Vehicle::write writes a literal 6 and has no branches.  read has SIX gates on the stream's version byte, which
// is why this function is 1,474 bytes against Vehicle::write's 964:
//
//   >= 1   the loadout, flags, team mask, name, mount list, position and heading.  Below it, nothing is read past
//          the version byte.
//   <  4   eight extra dwords, read into ONE local and discarded -- 32 bytes of a retired field set, between the
//          name and the mount list.
//   >= 2   the weapon table AND the material block.
//   >= 6   the weapon slot count exists at all.  On 2..5 the weapon loop is bounded by the component count
//          instead; on 6 it gets its own byte.
//   == 3   ONE more dword, read and discarded.  A band test, spelled as two separate compares of the reloaded
//          byte (`>= 4 skip` then `< 3 skip`), not a range.
//   >= 4   the AI profile.  Below it, the profile is explicitly zeroed -- the one gate with an else arm that
//          writes the object.
//   >= 5   the vehicle filename.
//
// So the version byte is load-bearing in both directions: older versions read MORE at the `< 4` gate and LESS
// at the `>= 4` gate.  Reading the ladder as monotonic gets one of the two wrong.
//
//=============================================================================================
// Six readings a tidier story gets wrong, each re-checked against the bytes
//=============================================================================================
//
// 1.  The version byte is signed, and is re-read from memory at every gate; it is never cached across blocks.
//     Because it is signed, a byte of 0x80..0xff is negative and fails the `>= 1` gate, so the entire body is
//     skipped.  Reading it as `UInt8` -- the natural choice for a version -- silently turns those 128 values into
//     the highest versions instead of the lowest.
//
// 2.  The component-code loop's bound is reloaded every iteration and is also signed.  That gives a maximum of 127
//     entries * 2 bytes = 254 bytes written into the code array, from a count the FILE chooses, with no bound
//     check against anything.  Reproduced with the original arithmetic rather than clamped; a clamp here would
//     be a repair, not a transcription.
//
// 3.  The two delete[] sites have opposite policies, and both are unguarded.  The material name is freed only
//     inside `flag != 0 && len != 0`: a false flag or a zero length leaves the OLD pointer in place, untouched.
//     The vehicle filename is freed and nulled unconditionally the moment version >= 5, before the length is even
//     read: a zero length leaves the field NULL.  A tidier account makes them uniform and is wrong in one
//     direction or the other.  Neither is null-tested before the free -- the same reading Vehicle::onRemove
//     already recorded for this class's two deletes.
//
// 4.  Not one stream read is checked.  Over forty calls through the stream's virtual read, and every return value
//     is discarded, including the two body reads that fill freshly allocated buffers.  The only status test in
//     the function is the single getStatus() at the very end.  A truncated stream therefore runs the whole ladder
//     on stale stack bytes and reports ReadError once at the end -- after the material name and the vehicle
//     filename have already been reallocated.
//
// 5.  The event's vtable is written three times into the same slot, and the first store is dead: the next store
//     overwrites it with nothing in between.  That is an inlined three-LEVEL constructor chain, not redundancy;
//     collapsing it to one assignment loses the fact that three classes are involved.
//
// 6.  The base's error is forwarded unexamined, exactly as in Vehicle::write: the epilogue is reached with the
//     base's result intact, so read can return OpenBlockError or UnregisteredClassError -- values its own tail
//     never produces.
//
// 7.  ONE `bool inGroup` for all six group bytes.  Each byte is read into its own UInt8, converted into the one
//     function-level flag before the group is fetched, and the flag is what setSlot gets.  Its twelve loop
//     mentions outweigh `this`, which is why the original code keeps `this` in a stack slot and reloads it at
//     every use, with the stream and `version` sharing registers with the flag and the first loop's counter; the
//     two later loops' counters stay in their slots.
//
//@WRITTEN 0x00482994 Vehicle::read
Persistent::Base::Error Vehicle::read( StreamIO &sio, int version, int user )
{
   // The base read: 4 + 4 + 12 == 20 bytes, the same 20 Vehicle::write's base emits and the same 20
   // inc/ssVehicleLoadout.h decodes from the .fvh files.  `version` and `user` are forwarded here and never
   // consulted again -- see the declaration comment.
   Error error = Parent::read( sio, version, user );
   if( error )
      return error;

   // The version byte, stream offset 20.  Int8, not UInt8 -- (1).
   Int8 verByte;
   sio.read( &verByte );

   Int8 componentCount = 0;                             // pre-zeroed before the gate

   if( verByte >= 1 )
   {
      // The definition id, stream offset 21, zero-extended.  The same byte
      // local then carries the three ghost flags.
      UInt8 b;
      sio.read( &b );
      definitionId = b;

      // The component count, stream offset 22, then the codes, TWO bytes
      // EACH,.  The bound is reloaded and sign-extended every iteration -- (2).
      sio.read( &componentCount );
      for( Int32 i = 0; i < componentCount; i++ )
         sio.read( &mountState.mountCodes[ i ] );

      // Three ghost flags back into the state word, one byte each, bits
      // 0x10, 0x20 and 0x40 -- exactly the three Vehicle::write emits, in the same order.  A zero
      // byte clears the bit.
      sio.read( &b );
      vehicleStateFlags.set( SS_VEHICLE_STATE_AIM_DRIVEN, b != 0 );
      sio.read( &b );
      vehicleStateFlags.set( SS_VEHICLE_STATE_SELECTION_TRACKED, b != 0 );
      sio.read( &b );
      vehicleStateFlags.set( SS_VEHICLE_STATE_POWER_ON_AT_STARTUP, b != 0 );

      // The team mask, FOUR bytes, straight into its member; then the name,
      // whose return value is discarded -- see #4.
      sio.read( &team );
      sio.readCharString( &objName );

      // Eight dwords read and discarded when the version is below 4, all
      // into the same local.  A retired field set, between the name and the mount-type list.
      if( verByte < 4 )
      {
         UInt32 discard;
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
         sio.read( &discard );
      }

      // The mount-type list, back into the loadout.
      weaponArray->unpackMountTypeList( &sio );

      // Twelve bytes of position and FOUR of heading, rebuilt into a
      // transform and handed to processEvent as a SimObjectTransformEvent (type 0x405).  Neither is
      // stored on `this`.  Vehicle::write's heading extraction
      // is this function's exact inverse on the one angle the format carries.
      Point3F pos;
      float heading;
      sio.read( 12, &pos );
      sio.read( &heading );

      EulerF angles( 0.0f, 0.0f, heading );
      TMat3F placement;
      placement.p = pos;
      angles.makeMatrix( &placement );
      placement.flags |= 2;                             // TMat3F's translation flag

      SimObjectTransformEvent event;
      event.tmat = placement;
      processEvent( &event );
   }

   // One length serves both name blocks below.
   Int32 len;
   bool inGroup;                                        // one flag for all six group bytes, set before the group is fetched

   // The second gate, on the reloaded byte -- (1).
   if( verByte >= 2 )
   {
      // Versions 2..5 walk the component count; version 6 reads its own slot count.  Slot-major, group 0, 1, 2 for each
      // slot, matching Vehicle::write.  Each byte has a local of its own and there is no null test on the array.
      if( verByte < 6 )
      {
         for( Int32 i = 0; i < componentCount; i++ )
         {
            UInt8 inFirst = 0;
            sio.read( &inFirst );
            inGroup = inFirst;
            weaponArray->getWeaponGroup( 0 )->setSlot( i, inGroup );
            UInt8 inSecond = 0;
            sio.read( &inSecond );
            inGroup = inSecond;
            weaponArray->getWeaponGroup( 1 )->setSlot( i, inGroup );
            UInt8 inThird = 0;
            sio.read( &inThird );
            inGroup = inThird;
            weaponArray->getWeaponGroup( 2 )->setSlot( i, inGroup );
         }
      }
      else
      {
         Int8 slotCount;
         sio.read( &slotCount );
         for( Int32 i = 0; i < slotCount; i++ )
         {
            UInt8 inFirst = 0;
            sio.read( &inFirst );
            inGroup = inFirst;
            weaponArray->getWeaponGroup( 0 )->setSlot( i, inGroup );
            UInt8 inSecond = 0;
            sio.read( &inSecond );
            inGroup = inSecond;
            weaponArray->getWeaponGroup( 1 )->setSlot( i, inGroup );
            UInt8 inThird = 0;
            sio.read( &inThird );
            inGroup = inThird;
            weaponArray->getWeaponGroup( 2 )->setSlot( i, inGroup );
         }
      }

      // The material name block -> its member: a presence byte, then a FOUR-byte length.
      // The old pointer is freed only when a non-empty name follows -- see #3.
      bool present;
      sio.read( &present );
      if( present )
      {
         sio.read( &len );
         if( len != 0 )
         {
            delete [] skinName;
            skinName = new char[ len + 1 ];
            sio.read( len, skinName );
            skinName[ len ] = 0;
         }
      }
   }

   // Exactly version 3 reads one more dword and discards it.
   if( verByte < 4 && verByte >= 3 )
   {
      UInt32 discard;
      sio.read( &discard );
   }

   // The AI profile.  The only gate with an else arm that writes the
   // OBJECT: below version 4 the field is zeroed rather than left alone.
   if( verByte >= 4 )
      sio.read( &aiProfileId );
   else
      aiProfileId = 0;

   // The vehicle filename.  The old pointer is freed and nulled
   // Before the length is read, unconditionally -- the opposite policy to the material name block above.  See #3.
   if( verByte >= 5 )
   {
      delete [] vehicleFileName;
      vehicleFileName = 0;

      sio.read( &len );
      if( len != 0 )
      {
         vehicleFileName = new char[ len + 1 ];
         sio.read( len, vehicleFileName );
         vehicleFileName[ len ] = 0;
      }
   }

   // The same getStatus test as Vehicle::write's, choosing 3 instead of 4.
   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}


//---------------------------------------------------------------------------------------------

//---------------------------------------------------------------------------------------------
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00482f58 Vehicle::write
Persistent::Base::Error Vehicle::write( StreamIO &sio, int version, int user )
{
   // Save bit 2 of the net flags and clear it, before the base call.
   bool wasDirty = netFlags.test( 2 );
   netFlags.clear( 2 );

   // The base write.  Its error is forwarded unexamined;
   // the dirty bit is NOT restored on that path.
   Persistent::Base::Error err = Parent::write( sio, version, user );
   if( err != Persistent::Base::Ok )
      return err;

   sio.write( (UInt8) 6 );
   sio.write( (UInt8) definitionId );               // one byte out of a dword field

   // The mount count of the definition, kept as an Int32 for the loop
   // below and written as its low byte.
   Int32 mountCount = ssVehicleDefRecord( definitionId )->mountPointDefinitions.size();
   sio.write( (UInt8) mountCount );

   // The component codes, two bytes each, walked from the component array.
   Int32 i;
   for( i = 0; i < mountCount; i++ )
      sio.write( mountState.mountCodes[ i ] );

   // Three ghost flags out of the state word, one byte each.
   sio.write( (bool) vehicleStateFlags.test( SS_VEHICLE_STATE_AIM_DRIVEN ) );
   sio.write( (bool) vehicleStateFlags.test( SS_VEHICLE_STATE_SELECTION_TRACKED ) );
   sio.write( (bool) vehicleStateFlags.test( SS_VEHICLE_STATE_POWER_ON_AT_STARTUP ) );

   sio.write( team );                               // the team mask, FOUR bytes
   sio.writeCharString( objName );
   weaponArray->packMountTypeList( &sio );
   sio.write( 12, &publishedTransform.p );
   float heading = computeHeadingFromVector( &publishedTransform );
   sio.write( heading );
   sio.write( (UInt8) weaponArray->mounts.size() );

   // The weapon group table: group 0, 1, 2 for each slot.
   for( i = 0; weaponArray->mounts.size() > i; i++ )
   {
      sio.write( weaponArray->getWeaponGroup( 0 )->getSlot( i ) );
      sio.write( weaponArray->getWeaponGroup( 1 )->getSlot( i ) );
      sio.write( weaponArray->getWeaponGroup( 2 )->getSlot( i ) );
   }

   // The material name block.  The flag, in the original's own branch
   // order; the same texture-override test is evaluated a second time below.
   bool present = skinName != 0 || ( esShapeInstance != 0 && esShapeInstance->shapeHasTextureOverride() );
   sio.write( present );
   Int32 len;
   if( present )
   {
      char buf[ 256 ];
      if( esShapeInstance != 0 && esShapeInstance->shapeHasTextureOverride() )
         esShapeInstance->shapeCopyWildcardTextureName( buf );
      else
         strcpy( buf, skinName );
      len = strlen( buf );
      sio.write( len );
      sio.write( len, buf );
   }

   sio.write( aiProfileId );                        // the AI profile, four bytes
   if( wasDirty )
      netFlags.set( 2 );                            // restored HERE, before the file name

   // The vehicle file name: a four-byte length, then the characters.
   len = vehicleFileName ? strlen( vehicleFileName ) : 0;
   sio.write( len );
   if( len )
      sio.write( len, vehicleFileName );

   // sio->vtbl[0] is StreamIO::getStatus; non-zero becomes WriteError.
   return ( sio.getStatus() == STRM_OK ) ? Persistent::Base::Ok : Persistent::Base::WriteError;
}
