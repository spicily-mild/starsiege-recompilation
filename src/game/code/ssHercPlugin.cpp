//
// ssHercPlugin.cpp -- HercPlugin, the original game-layer console plugin: init,
// endFrame, loadAllVehicleDefinitions and the console callback.  Split from ssSquadOrder.cpp: its data (the
// collision-detail byte, then its string pool) is a module of its own in the original.
//

#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>
#include <ssCampaignSquadState.h>
#include <ssMissionBriefState.h>
#include <herc.h>
#include <tank.h>
#include <simGame.h>
#include <simSetIterator.h>
#include <ssSetWalk.h>
#include <ssTeamRelation.h>
#include <simTerrain.h>
#include <MissionEditor.h>
#include <ssOnAddInit.h>
#include <turret.h>
#include <joinEvents.h>
#include <cameraEvents.h>
#include <forceScopeHandler.h>
#include <FearPlayerPSC.h>
#include <simCameraEasy.h>
#include <simCameraOrbit.h>
#include <ssPlayerRep.h>

#include <weaponArray.h>

extern VectorPtr<VehicleDefinition *> gSsVehicleDefinitions;
extern VectorPtr<SimObject *> gSSAiTrackedObjects;       // defined in aiManeuverFiring.cpp


//=============================================================================================
//
//=============================================================================================
//
// The class, its layout and its registration: inc/ssHercPlugin.h.
#include <hercPlugin.h>

bool  gSSCollisionDetail = false;
extern Int32 gSSAiFormationModeFix; // stable build: aiManeuverFiring.cpp, $AI::formationModeFix (0 = 1.004)
#line 47

void appendGlobalObject( SimObject *in_object );
float computeHeadingFromVector( const RMat3F *transform );


// Registers every command on the plugin's console, with the plugin as the callback.
//@WRITTEN 0x004a653c HercPlugin::init
void HercPlugin::init()
{
   console->addCommand( Cmd_goto, "goto", this );
   console->addCommand( Cmd_drop, "drop", this );
   console->addCommand( Cmd_redrop, "redrop", this );
   console->addCommand( Cmd_fov, "fov", this );
   console->addCommand( Cmd_nightVision, "nightVision", this );
   console->addCommand( Cmd_order, "order", this );
   console->addCommand( Cmd_orderSquadMate, "orderSquadMate", this );
   console->addCommand( Cmd_CollisionDetail, "CollisionDetail", this );
   console->addCommand( Cmd_cloneVehicle, "cloneVehicle", this );
   console->addCommand( Cmd_setVehicleSpecialIdentity, "setVehicleSpecialIdentity", this );
   console->addCommand( Cmd_addVehicleMass, "addVehicleMass", this );
   console->addCommand( Cmd_setShapeVisibility, "setShapeVisibility", this );
   console->addCommand( Cmd_getVehicleName, "getVehicleName", this );
   console->addCommand( Cmd_getVehicleAvailableMass, "getVehicleAvailableMass", this );
   console->addCommand( Cmd_setTurretOwner, "setTurretOwner", this );
   console->addCommand( Cmd_setHercOwner, "setHercOwner", this );
   console->addCommand( Cmd_setPilotId, "setPilotId", this );
   console->addCommand( Cmd_setVehicleRadarVisible, "setVehicleRadarVisible", this );
   console->addCommand( Cmd_setCombatCamera, "setCombatCamera", this );
   console->addCommand( Cmd_setDominantCamera, "setDominantCamera", this );
   console->addCommand( Cmd_setFlybyCamera, "setFlybyCamera", this );
   console->addCommand( Cmd_setTowerCamera, "setTowerCamera", this );
   console->addCommand( Cmd_setPlayerCamera, "setPlayerCamera", this );
   console->addCommand( Cmd_setOrbitCamera, "setOrbitCamera", this );
   console->addCommand( Cmd_cameraLockFocus, "cameraLockFocus", this );
   console->addCommand( Cmd_orbitPlayer, "orbitPlayer", this );
   console->addCommand( Cmd_combatCamera, "combatCamera", this );
   console->addCommand( Cmd_targetPrimaryCamera, "targetPrimaryCamera", this );
   console->addCommand( Cmd_targetSecondaryCamera, "targetSecondaryCamera", this );
   console->addCommand( Cmd_freeLookCamera, "freeLookCamera", this );
   console->addCommand( Cmd_flybyCamera, "flybyCamera", this );
   console->addCommand( Cmd_towerCamera, "towerCamera", this );
   console->addCommand( Cmd_getComponentCount, "getComponentCount", this );
   console->addCommand( Cmd_getComponentId, "getComponentId", this );
   console->addCommand( Cmd_getWeaponCount, "getWeaponCount", this );
   console->addCommand( Cmd_getWeaponId, "getWeaponId", this );
   console->addCommand( Cmd_forceScope, "forceScope", this );
   console->addCommand( Cmd_getTargetId, "getTargetId", this );
   console->addCommand( Cmd_dumpDamage, "dumpDamage", this );
   console->addCommand( Cmd_getTerrainHeight, "getTerrainHeight", this );
   console->addCommand( Cmd_forceCommandPopup, "forceCommandPopup", this );
   console->addCommand( Cmd_componentIsInPlanetInventory, "componentIsInPlanetInventory", this );
   console->addCommand( Cmd_weaponIsInPlanetInventory, "weaponIsInPlanetInventory", this );
   console->addCommand( Cmd_localNavIgnoreObject, "localNavIgnoreObject", this );
   console->addCommand( Cmd_localNavIgnoreEverything, "localNavIgnoreEverything", this );
   console->addCommand( Cmd_getVehicleTechBase, "getVehicleTechBase", this );
   console->addCommand( Cmd_violate, "violate", this );
   console->addVariable( 0, "$AI::formationModeFix", CMDConsole::Int, &gSSAiFormationModeFix );   // stable build: 0 = 1.004
#line 103

   m_reserved[ 1 ] = 0;
   m_reserved[ 2 ] = 0;
   m_reserved[ 0 ] = 0;
   m_reserved[ 3 ] = 0;
   m_reservedByte = 0;
}


//@WRITTEN 0x004a6934 HercPlugin::endFrame
void HercPlugin::endFrame()
{
}

// The "$CreateVehAccessKey" arm's loop: for every definition that is not restricted and is
// pilotable, builds a Herc or a Tank from it, stores it under "vehicles\<display name>.fvh" and
// reports "<name>: Ok" or "<name>: ERROR" on the global console.  A flyer definition is skipped.
//@WRITTEN 0x004a6938 HercPlugin::loadAllVehicleDefinitions
void HercPlugin::loadAllVehicleDefinitions()
{
   VectorPtr<VehicleDefinition *> *definitions = &gSsVehicleDefinitions;
   for( Int32 i = 0; i < definitions->size(); i++ )
   {
      VehicleDefinition *definition = (*definitions)[ i ];
      if( definition->restricted )
         continue;
      if( !definition->pilotable0D )
         continue;
      Vehicle *vehicle = 0;
      HercDefinition *hercDefinition = dynamic_cast<HercDefinition *>( definition );
      TankDefinition *tankDefinition = dynamic_cast<TankDefinition *>( definition );
      FlyerDefinition *flyerDefinition = dynamic_cast<FlyerDefinition *>( definition );
      if( hercDefinition )
         vehicle = new Herc( hercDefinition->definitionId, 0 );
      else if( tankDefinition )
         vehicle = new Tank( tankDefinition->definitionId, 0 );
      else if( flyerDefinition )
         continue;
      const char *name = SimTagDictionary::getString( manager, definition->displayNameTag );
      if( vehicle )
      {
         char fileName[ 256 ];
         sprintf( fileName, "vehicles\\%s.fvh", name );
         if( vehicle->fileStore( fileName, 0 ) == 0 )
            Console->printf( "%s: Ok", name );
         else
            Console->printf( "%s: ERROR", name );
         delete vehicle;
      }
      else
         Console->printf( "%s: ERROR", name );
   }
}

// Runs one console command by id.  Every command first finds the client and server managers and
// the mission editor.
//@WRITTEN 0x004a6ae8 HercPlugin::consoleCallback
const char *HercPlugin::consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] )
{
   SimManager *clientManager = SimGame::get()->getManager( SimGame::CLIENT );
   SimManager *serverManager = SimGame::get()->getManager( SimGame::SERVER );
   bool remove;

   MissionEditor *editor = 0;                                                   // never read
   if( SimObject *editorObject = clientManager->findObject( "MissionEditor" ) )
      editor = dynamic_cast<MissionEditor *>( editorObject );

   switch( id )
   {
      //------------------------------------------------------------------ 25 setPilotId
      // Server world.  argc must be exactly 3; an object that is not found is silently ignored.  A
      // set is walked with SimSetIterator and every Vehicle in it gets the
      // profile; otherwise a Vehicle does.
      case Cmd_setPilotId:
         if( argc == 3 )
         {
            Int32      pilotId = atoi( argv[2] );
            SimObject *obj     = serverManager ? serverManager->findObject( argv[1] ) : 0;   // stable build: NULL test
            if( obj == 0 )
               break;
            SimSet  *set = dynamic_cast<SimSet *>( obj );
            Vehicle *veh = dynamic_cast<Vehicle *>( obj );
            if( set != 0 )
            {
               for( SimSetIterator itr( set ); *itr; ++itr )
               {
                  veh = dynamic_cast<Vehicle *>( *itr );
                  if( veh != 0 )
                     veh->setAiProfileAndReload( pilotId );
               }
               break;
            }
            if( veh != 0 )
               veh->setAiProfileAndReload( pilotId );
            break;
         }
         console->printf( "SetPilotId( vehicleId, pilotId );" );
         break;

      //------------------------------------------------------------------ 24 setHercOwner
      // Server world.  argv[1] is the slave
      // (a vehicle or a set of them), argv[2] the owner (a vehicle, a set, or "0" for none); a
      // fourth argument removes instead of adding.  The sets are walked with the original inline,
      // non-recursive objectList walk (SSSetWalk).
      case Cmd_setHercOwner:
         if( argc >= 3 )
         {
            SimObject *slaveObject = serverManager ? serverManager->findObject( argv[1] ) : 0;   // stable build: NULL test
            if( slaveObject != 0 )
            {
               SimSet *slaveSet = dynamic_cast<SimSet *>( slaveObject );
               SimSet           *ownerSet = 0;
               Vehicle *slave    = dynamic_cast<Vehicle *>( slaveObject );
               Vehicle *owner    = 0;
               remove = ( argc == 4 );
               SimObject *ownerObject = 0;
               if( stricmp( argv[2], "0" ) != 0 )
                  ownerObject = serverManager->findObject( argv[2] );
               if( ownerObject != 0 )
               {
                  ownerSet = dynamic_cast<SimSet *>( ownerObject );
                  owner    = dynamic_cast<Vehicle *>( ownerObject );
               }

               if( slaveSet != 0 )
               {
                  for( SSSetWalk i( slaveSet ); *i != 0; ++i )
                  {
                     if( ownerSet != 0 )
                     {
                        for( SSSetWalk j( ownerSet ); *j != 0; ++j )
                        {
                           Vehicle *v = dynamic_cast<Vehicle *>( *i );
                           if( v != 0 )
                           {
                              if( remove )
                                 v->eraseAllOwnerIds( ( *j )->getId() );
                              else
                                 v->pushOrClearOwnerIds( ( *j )->getId() );
                           }
                        }
                     }
                     else if( owner != 0 )
                     {
                        Vehicle *v = dynamic_cast<Vehicle *>( *i );
                        if( v != 0 )
                        {
                           if( remove )
                              v->eraseAllOwnerIds( owner->getId() );
                           else
                              v->pushOrClearOwnerIds( owner->getId() );
                        }
                     }
                     else
                     {
                        Vehicle *v = dynamic_cast<Vehicle *>( *i );
                        if( v != 0 )
                           v->pushOrClearOwnerIds( 0 );
                     }
                  }
                  break;
               } if( slave == 0 ) break;   // stable build: the wrong kind of object
               if( ownerSet != 0 )
               {
                  for( SSSetWalk j( ownerSet ); *j != 0; ++j )
                  {
                     if( remove )
                        slave->eraseAllOwnerIds( ( *j )->getId() );
                     else
                        slave->pushOrClearOwnerIds( ( *j )->getId() );
                  }
                  break;
               }
               else if( owner != 0 )
               {
                  if( remove )
                     slave->eraseAllOwnerIds( owner->getId() );
                  else
                     slave->pushOrClearOwnerIds( owner->getId() );
                  break;
               }
               slave->pushOrClearOwnerIds( 0 );
               break;
            }
            console->printf( "%s", avar( "SetHercOwner: Herc not found %s", argv[1] ) );
            break;
         }
         console->printf( "SetHercOwner(%%slaveId, %%ownerId); // id's may be group's" );
         break;

      //------------------------------------------------------------------ 23 setTurretOwner
      case Cmd_setTurretOwner:
         if( argc >= 3 )
         {
            SimObject *slaveObject = serverManager ? serverManager->findObject( argv[1] ) : 0;   // stable build: NULL test
            if( slaveObject != 0 )
            {
               SimSet *slaveSet = dynamic_cast<SimSet *>( slaveObject );
               SimSet           *ownerSet = 0;
               Turret           *slave    = dynamic_cast<Turret *>( slaveObject );
               Vehicle *owner    = 0;
               remove = ( argc == 4 );
               SimObject *ownerObject = 0;
               if( stricmp( argv[2], "0" ) != 0 )
                  ownerObject = serverManager->findObject( argv[2] );
               if( ownerObject != 0 )
               {
                  ownerSet = dynamic_cast<SimSet *>( ownerObject );
                  owner    = dynamic_cast<Vehicle *>( ownerObject );
               }

               if( slaveSet != 0 )
               {
                  for( SSSetWalk i( slaveSet ); *i != 0; ++i )
                  {
                     if( ownerSet != 0 )
                     {
                        for( SSSetWalk j( ownerSet ); *j != 0; ++j )
                        {
                           Turret *t = dynamic_cast<Turret *>( *i );
                           if( t != 0 )
                           {
                              if( remove )
                                 t->removeOwner( ( *j )->getId() );
                              else
                                 t->addOwner( ( *j )->getId() );
                           }
                        }
                     }
                     else if( owner != 0 )
                     {
                        Turret *t = dynamic_cast<Turret *>( *i );
                        if( t != 0 )
                        {
                           if( remove )
                              t->removeOwner( owner->getId() );
                           else
                              t->addOwner( owner->getId() );
                        }
                     }
                     else
                     {
                        Turret *t = dynamic_cast<Turret *>( *i );
                        if( t != 0 )
                           t->addOwner( 0 );
                     }
                  }
                  break;
               } if( slave == 0 ) break;   // stable build: the wrong kind of object
               if( ownerSet != 0 )
               {
                  for( SSSetWalk j( ownerSet ); *j != 0; ++j )
                  {
                     if( remove )
                        slave->removeOwner( ( *j )->getId() );
                     else
                        slave->addOwner( ( *j )->getId() );
                  }
                  break;
               }
               else if( owner != 0 )
               {
                  if( remove )
                     slave->removeOwner( owner->getId() );
                  else
                     slave->addOwner( owner->getId() );
                  break;
               }
               slave->addOwner( 0 );
               break;
            }
            console->printf( "%s", avar( "SetTurretOwner: Herc not found %s", argv[1] ) );
            break;
         }
         console->printf( "SetTurretOwner(%%slaveId,%%ownerId); // id's may be group's" );
         break;

      //------------------------------------------------------------------ 16 order
      // "Order: too few..." goes through avar first.
      case Cmd_order:
         if( serverManager == 0 )
         {
            con->printf( "No server manager" );
            break;
         }
         if( argc > 2 )
         {
            SimObject *primary = serverManager->findObject( argv[1] );
            if( primary != 0 )
            {
               if( dynamic_cast<Turret *>( primary ) != 0 )
                  turretOrderCommand( con, argc, argv );
               else
                  parseSquadOrder( con, argc, argv, false );
               break;
            }
            con->printf( "parseOrder: unable to locate primary object %s", argv[1] );
            break;
         }
         con->printf( avar( "Order: too few arguments.  Order( obj, order, [params] );" ) );
         break;

      //------------------------------------------------------------------ 17 orderSquadMate
      // The same arm with parseSquadOrder's squad-mate flag set.
      case Cmd_orderSquadMate:
         if( serverManager == 0 )
         {
            con->printf( "No server manager" );
            break;
         }
         if( argc > 2 )
         {
            SimObject *primary = serverManager->findObject( argv[1] );
            if( primary != 0 )
            {
               if( dynamic_cast<Turret *>( primary ) != 0 )
                  turretOrderCommand( con, argc, argv );
               else
                  parseSquadOrder( con, argc, argv, true );
               break;
            }
            con->printf( "parseOrder: unable to locate primary object %s", argv[1] );
            break;
         }
         con->printf( avar( "Order: too few arguments.  Order( obj, order, [params] );" ) );
         break;

      case Cmd_createVehAccessKey:
         if( Console->getIntVariable( "$CreateVehAccessKey", 0 ) == 0x2d8633 )
         {
            loadAllVehicleDefinitions();
         }
         break;

      //------------------------------------------------------------------ 8 CollisionDetail
      // a sign-extending compare and borrow sequence -- the byte becomes
      // (byte == 0).  Then the global Console evaluates the bounding-box toggle, echo false.
      case Cmd_CollisionDetail:
         gSSCollisionDetail = !gSSCollisionDetail;
         Console->evaluate( "SimShape::toggleBoundingBox();", false, 0, 0 );
         break;

      // redrop: server only.  No argc test; argv[1] is looked up as given and the vehicle is put
      // back on a drop point.
      case Cmd_redrop:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            con->printf( "redrop: only in the server" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               con->printf( "redrop: unable to find vehicle \"%s\"", argv[1] );
               break;
            }
            veh->dropPointIndex = Vehicle::DropPointInGroup;
            veh->chooseDropPointTransform();
         }
         break;

      // drop: client only.  argc 1 or 2; the drop point number is not read, both forms send the
      // same vehicle create request.
      case Cmd_drop:
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            con->printf( "drop: only works on a client" );
            break;
         }
         if( argc != 1 && argc != 2 )
         {
            con->printf( "drop [dropPointNo]" );
            break;
         }
         {
            VehicleCreateRequestEvent *ev = new VehicleCreateRequestEvent;
            ev->index    = -2;
            ev->senderId = manager->getId();
            ev->address.set( PlayerManagerId, 0x800 );
            manager->postCurrentEvent( ev );
         }
         break;

      case Cmd_fov:
         if( argc != 2 )
         {
            con->printf( "fov radians" );
            break;
         }
         {
            float fov = atof( argv[1] );
            if( fov == 0.0f )
               break;
            // stable build: 1.004 cast the list inside the set "squad" to a Vehicle and set its zoom: a crash
            // without that set, and otherwise a write past the list. It never changed the view, so it does nothing
            // here (scripts call it with degrees, the usage says radians).
         }
         break;

      //------------------------------------------------------------------ 20 setVehicleSpecialIdentity
      // f/F/0 turns the marker off; anything
      // else turns it on with the style from argv[3]'s first letter when argc == 4:
      // b/B 1, r/R 2, p/P 3, anything else 0.
      case Cmd_setVehicleSpecialIdentity:
         if( argc < 3 )
         {
            console->printf( "setVehicleSpecialIdentity id on/off [Yellow/B/R/P]" );
            break;
         }
         {
            Vehicle *veh = dynamic_cast<Vehicle *>(
                                       manager->findObject( (SimObjectId) atoi( argv[1] ) ) );
            if( veh == 0 )
            {
               console->printf( "setVehicleSpecialIdentity: %d not found", atoi( argv[1] ) );
               break;
            }
            char onOff = argv[2][0];
            if( onOff == 'f' || onOff == 'F' || onOff == '0' )
            {
               veh->setObjectHighlightMarker( false, 0 );
               break;
            }
            Int32 style = 0;
            if( argc == 4 )
            {
               switch( argv[3][0] )
               {
                  case 'b': case 'B': style = 1; break;
                  case 'r': case 'R': style = 2; break;
                  case 'p': case 'P': style = 3; break;
               }
            }
            veh->setObjectHighlightMarker( true, style );
         }
         break;

      case Cmd_addVehicleMass:
         if( argc < 3 )
         {
            console->printf( "addVehicleMass id metricTons" );
            break;
         }
         {
            Vehicle *veh = dynamic_cast<Vehicle *>(
                                       manager->findObject( (SimObjectId) atoi( argv[1] ) ) );
            if( veh == 0 )
            {
               console->printf( "addVehicleMass: %d not found", atoi( argv[1] ) );
               break;
            }
            float tons = atof( argv[2] );
            veh->addedMass += tons;
            veh->getVehicleDefinition();
         }
         break;

      case Cmd_getVehicleName:
         if( argc < 2 )
         {
            console->printf( "getVehicleName id" );
            break;
         }
         {
            Vehicle *veh = dynamic_cast<Vehicle *>(
                                       manager->findObject( (SimObjectId) atoi( argv[1] ) ) );
            if( veh == 0 )
            {
               console->printf( "getVehicleName: %d not found", atoi( argv[1] ) );
               break;
            }
            const char *tag = SimTagDictionary::getString( manager, veh->vehicleDefinition->displayNameTag );
            if( tag != 0 )
               strcpy( m_text, tag );
            else
               strcpy( m_text, "none" );
            return m_text;
         }

      // Registered as getVehicleAvailableMass; the messages still say getVehicleMass.  The value is
      // the definition's maximum mass minus the vehicle's total mass.
      case Cmd_getVehicleAvailableMass:
         if( argc < 2 )
         {
            console->printf( "getVehicleMass id" );
            break;
         }
         {
            Vehicle *veh = dynamic_cast<Vehicle *>(
                                       manager->findObject( (SimObjectId) atoi( argv[1] ) ) );
            if( veh == 0 )
            {
               console->printf( "getVehicleMass: %d not found", atoi( argv[1] ) );
               break;
            }
            sprintf( m_text, "%f", ssVehicleDefRecord( veh->definitionId )->maxMass - veh->totalMass );
            return m_text;
         }

      case Cmd_setShapeVisibility:
         if( argc < 3 )
         {
            console->printf( "setShapeVisibility id t/f" );
            break;
         }
         {
            StaticShape *shape = dynamic_cast<StaticShape *>(
                                      manager->findObject( (SimObjectId) atoi( argv[1] ) ) );
            if( shape == 0 )
            {
               console->printf( "setShapeVisibility: %s not found", argv[1] );
               break;
            }
            char visible = argv[2][0];
            if( visible == 'f' || visible == 'F' || visible == '0' )
            {
               shape->m_v5FlagA = false;
               shape->setMaskBits( StaticShape::NetMaskVisibility );
               break;
            }
            shape->m_v5FlagA = true;
            shape->setMaskBits( StaticShape::NetMaskVisibility );
         }
         break;

      case Cmd_orbitPlayer:
         if( argc != 4 )
         {
            console->printf( "orbitPlayer(dist, az, inc)" );
            break;
         }
         {
            SimObject *orbitCamera = manager->findObject( "orbitCamera" );
            if( orbitCamera == 0 )
            {
               console->printf( "can't find orbitCamera" );
               break;
            }
            SimObject *player = manager->findObject( "player" );
            if( player == 0 )
            {
               SimObject *ghosts = manager->findObject( "GhostGroup" );
               if( ghosts != 0 )
               {
                  player = ( (SimGroup *) ghosts )->findObject( "player" );
                  if( player == 0 )
                  {
                     console->printf( "can't find player" );
                     break;
                  }
               }
            }
            ( (SimCameraOrbit *) orbitCamera )->setOrbit( player,
               atof( argv[1] ),
               atof( argv[2] ) * SS_DEG_TO_RAD
                  + computeHeadingFromVector( &( (SimMovement *) player )->getTransform() ),
               atof( argv[3] ) * SS_DEG_TO_RAD );
            Console->evaluate( "focusCamera(\"orbitCamera\");", true, 0, 0 );
         }
         // No break: the original arm falls through into getWeaponCount.

      //------------------------------------------------------------------ 28 getWeaponCount
      case Cmd_getWeaponCount:
         if( argc != 2 )
         {
            Console->printf( "getWeaponCount(%objectId)" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "vehicle \"%s\" not found", argv[1] );
               break;
            }
            sprintf( m_text, "%d", veh->weaponArrayCount() );
            return m_text;
         }

      //------------------------------------------------------------------ 29 getWeaponId
      case Cmd_getWeaponId:
         if( argc != 3 )
         {
            Console->printf( "getWeaponId(%objectId, %weaponIndex)" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "vehicle \"%s\" not found", argv[1] );
               break;
            }
            sprintf( m_text, "%d", veh->mountGroupIdByOrdinal( atoi( argv[2] ) ) );
            return m_text;
         }

      // The number of loadout slots whose damage ratio is above zero.
      case Cmd_getComponentCount:
         if( argc != 2 )
         {
            Console->printf( "getComponentCount(%objectId)" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "vehicle \"%s\" not found", argv[1] );
               break;
            }
            sprintf( m_text, "%d", veh->countLiveEntriesInTable() );
            return m_text;
         }

      // The code of the argv[2]'th such slot, or -1.
      case Cmd_getComponentId:
         if( argc != 3 )
         {
            Console->printf( "getComponentId(%objectId, %componentIndex)" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "vehicle \"%s\" not found", argv[1] );
               break;
            }
            sprintf( m_text, "%d",
                     veh->nthLiveEntryCodeInTable( atoi( argv[2] ) ) );
            return m_text;
         }

      //------------------------------------------------------------------ 30 componentIsInPlanetInventory
      case Cmd_componentIsInPlanetInventory:
         if( !gCampaignRoster.saveGameLoaded || gCampaignRoster.campaign->isTraining )
         {
            Console->printf( "componentIsInPlanetInventory: only valid in single player, non-training" );
            break;
         }
         if( argc != 2 )
         {
            Console->printf( "componentIsInPlanetInventory(%componentId)" );
            break;
         }
         {
            // The brief's planet is read with no null test (gSsCurrentMissionBrief may be 0 here, as in the original).
            SaveGame::Inventory *planet =
               gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
            Int32 componentId = atoi( argv[1] );
            if( componentId == 0 )
            {
               Console->printf( "componentIsInPlanetInventory: \"%s\" bad component id", argv[1] );
               break;
            }
            return planet->m_componentQuota[componentId] == 0 ? "False" : "True";
         }

      //------------------------------------------------------------------ 31 weaponIsInPlanetInventory
      case Cmd_weaponIsInPlanetInventory:
         if( !gCampaignRoster.saveGameLoaded || gCampaignRoster.campaign->isTraining )
         {
            Console->printf( "weaponIsInPlanetInventory: only valid in single player, non-training" );
            break;
         }
         if( argc != 2 )
         {
            Console->printf( "componentIsInPlanetInventory(%componentId)" );
            break;
         }
         {
            SaveGame::Inventory *planet =
               gCampaignRoster.campaign->findPlanetByName( gSsCurrentMissionBrief->planet );
            Int32 weaponId = atoi( argv[1] );
            if( weaponId == 0 )
            {
               Console->printf( "componentIsInPlanetInventory: \"%s\" bad component id", argv[1] );
               break;
            }
            return planet->m_weaponQuota[weaponId] == 0 ? "False" : "True";
         }

      case Cmd_combatCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            Console->printf( "FreeLookCamera: only on client" );
            break;
         }
         {
            PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
            Vehicle *vehicle = psc ? psc->ssGetControlObject() : 0;   // stable build: no game, no stream
            float      angle   = 0.52359879f;
            Int32      side    = 0;
            if( argc > 1 && ( argv[1][0] == 'r' || argv[1][0] == 'R' ) )
               side = 1;
            if( argc > 2 )
               angle = atof( argv[2] ) * SS_DEG_TO_RAD;
            if( vehicle == 0 )
               break;
            SimObject *target = vehicle->trackedTarget;
            SimCameraEasy *cam    = (SimCameraEasy *) manager->findObject( "easyCamera" );
            if( target == 0 || cam == 0 )
               break;
            cam->bindCombat( vehicle, target, angle, side );
            Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         }
         break;

      // freeLookCamera: client only.  The "easyCamera" object, when there is one, is released to
      // free flight and focused.  Both paths then fall through into targetPrimaryCamera's arm.
      case Cmd_freeLookCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            Console->printf( "FreeLookCamera: only on client" );
            break;
         }
         {
            SimCameraEasy *cam = (SimCameraEasy *) manager->findObject( "easyCamera" );
            if( cam )
            {
               cam->release();
               Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
            }
         }
         // FALL through.

      //------------------------------------------------------------------ 41, 42 targetPrimary/SecondaryCamera
      // Client ONLY.  The vehicle and its tracked target, as combatCamera; an object offset
      // (0, -25, 12) with argv[1] / argv[2] replacing y / z.  targetPrimaryCamera and, through the
      // fall-through from freeLookCamera, freeLookCamera bind eye-on-target (mode 3); every other
      // id that reaches here binds eye-on-vehicle (mode 2).
      case Cmd_targetPrimaryCamera:
      case Cmd_targetSecondaryCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            Console->printf( "TargetPrimaryCamera: only on client" );
            break;
         }
         {
            PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
            Vehicle *vehicle = psc ? psc->ssGetControlObject() : 0;   // stable build: no game, no stream
            Point3F    offset( 0.0f, -25.0f, 12.0f );
            if( argc > 1 )
               offset.y = atof( argv[1] );
            if( argc > 2 )
               offset.z = atof( argv[2] );
            if( vehicle == 0 )
               break;
            SimObject *target = vehicle->trackedTarget;
            SimCameraEasy *cam    = (SimCameraEasy *) manager->findObject( "easyCamera" );
            if( target == 0 || cam == 0 )
               break;
            if( id == Cmd_targetPrimaryCamera )
               cam->bindBetween( vehicle, target, offset );
            else
               cam->bindBetweenReversed( vehicle, target, offset );
            Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         }
         break;

      //------------------------------------------------------------------ 44, 45 flybyCamera, towerCamera
      // Client ONLY.  The vehicle; an object offset (0, 0, 5) with argv[1] replacing z and a camera
      // offset (-6, 40, 2) with argv[2..4] replacing x, y, z.  The camera is looked up before the
      // vehicle is tested.  flybyCamera (id 0x2c) places the camera in the vehicle's frame (mode
      // 4), towerCamera at the camera offset as a world position (mode 5).
      case Cmd_flybyCamera:
      case Cmd_towerCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
         {
            Console->printf( "FlybyCamera: only on client" );
            break;
         }
         {
            PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
            Vehicle *vehicle = psc ? psc->ssGetControlObject() : 0;   // stable build: no game, no stream
            Point3F    objectOffset( 0.0f, 0.0f, 5.0f );
            Point3F    cameraOffset( -6.0f, 40.0f, 2.0f );
            if( argc > 1 )
               objectOffset.z = atof( argv[1] );
            if( argc > 2 )
               cameraOffset.x = atof( argv[2] );
            if( argc > 3 )
               cameraOffset.y = atof( argv[3] );
            if( argc > 4 )
               cameraOffset.z = atof( argv[4] );
            SimCameraEasy *cam = (SimCameraEasy *) manager->findObject( "easyCamera" );
            if( vehicle == 0 || cam == 0 )
               break;
            if( id == Cmd_flybyCamera )
               cam->bindAtObject( vehicle, objectOffset, cameraOffset );
            else
               cam->bindAtPoint( vehicle, objectOffset, cameraOffset );
            Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         }
         break;

      //------------------------------------------------------------------ 48 forceScope
      // A SimNetObject is added to object 0x289's (ForceScopeHandler, SimForceScopeHandlerId)
      // scope list for argv[2] seconds, or 2.0 by default.  The handler is fetched
      // After the timeout is computed and used with no null test.
      case Cmd_forceScope:
         if( argc < 2 )
         {
            Console->printf( "forceScope(%%object, [%timeoutTime])" );
            break;
         }
         {
            SimNetObject *obj = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( obj == 0 )
            {
               Console->printf( "forceScope: can't find \"%s\"", argv[1] );
               break;
            }
            if( ForceScopeHandler::find( manager ) == 0 ) break; if( argc > 2 )   // stable build: NULL test
               ForceScopeHandler::find( manager )->forceScope( obj, atof( argv[2] ) );
            else
               ForceScopeHandler::find( manager )->forceScope( obj, 2.0f );
         }
         break;

      // A net object of the right type gets its radar-visible status flag set or cleared; anything
      // else is left alone.  f, F or 0 means false.
      case Cmd_setVehicleRadarVisible:
         if( argc != 3 )
         {
            Console->printf( "setVehicleRadarVisible(%%object, true | false)" );
            break;
         }
         {
            SimNetObject *obj = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( obj == 0 )
            {
               Console->printf( "setVehicleRadarVisible: can't find \"%s\"", argv[1] );
               break;
            }
            bool visible = true;
            if( argv[2][0] == 'f' || argv[2][0] == 'F' || argv[2][0] == '0' )
               visible = false;
            if( ( obj->getType() & SimVehicleObjectType ) )
               ( (Vehicle *) obj )->setStatusFlag( SS_VEHICLE_STATUS_RADAR_VISIBLE, visible );
         }
         break;

      case Cmd_setCombatCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setCombatCamera: only on server" );
            break;
         }
         if( argc != 5 )
         {
            Console->printf( "setCombatCamera(object0, object1, L | R, angle" );
            break;
         }
         {
            SimNetObject *object0 = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( object0 == 0 )
            {
               Console->printf( "setCombatCamera: \"%s\" is non-existent or non-net object", argv[1] );
               break;
            }
            SimNetObject *object1 = dynamic_cast<SimNetObject *>( manager->findObject( argv[2] ) );
            if( object1 == 0 )
            {
               Console->printf( "setCombatCamera: \"%s\" is non-existent or non-net object", argv[2] );
               break;
            }
            SimCameraEasyEvent ev;
            ev.mode    = 1;
            ev.object0 = object0;
            ev.object1 = object1;
            ev.side    = 0;
            if( argv[3][0] == 'r' || argv[3][0] == 'R' )
               ev.side = 1;
            ev.angle = atof( argv[4] ) * SS_DEG_TO_RAD;
            postCameraEasyEvent( manager, &ev );
         }
         break;

      //------------------------------------------------------------------ 34 setDominantCamera
      // Server ONLY.  Mode 2: two objects and an object offset, default (0, -25, 12), each
      // coordinate replaced by argv[3..5] when given.
      case Cmd_setDominantCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setDominantCamera: only on server" );
            break;
         }
         if( argc < 3 )
         {
            Console->printf( "setDominantCamera(object0, object1, [ x, y, z ]" );
            break;
         }
         {
            SimNetObject *object0 = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( object0 == 0 )
            {
               Console->printf( "setDominantCamera: \"%s\" is non-existent or non-net object", argv[1] );
               break;
            }
            SimNetObject *object1 = dynamic_cast<SimNetObject *>( manager->findObject( argv[2] ) );
            if( object1 == 0 )
            {
               Console->printf( "setDominantCamera: \"%s\" is non-existent or non-net object", argv[2] );
               break;
            }
            SimCameraEasyEvent ev;
            ev.mode    = 2;
            ev.object0 = object0;
            ev.object1 = object1;
            ev.objectOffset.x = 0.0f;
            ev.objectOffset.y = -25.0f;
            ev.objectOffset.z = 12.0f;
            if( argc > 3 )
               ev.objectOffset.x = atof( argv[3] );
            if( argc > 4 )
               ev.objectOffset.y = atof( argv[4] );
            if( argc > 5 )
               ev.objectOffset.z = atof( argv[5] );
            postCameraEasyEvent( manager, &ev );
         }
         break;

      //------------------------------------------------------------------ 35 setFlybyCamera
      // Server ONLY.  Mode 4: one object; camera offset default (-6, 40, 2) from argv[2..4],
      // object offset default (0, 0, 5) from argv[5..7].
      case Cmd_setFlybyCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setFlybyCamera: only on server" );
            break;
         }
         if( argc < 2 )
         {
            Console->printf( "setFlybyCamera(object, [ cameraOffsetX, Y, Z, objectOffsetX, Y, Z]" );
            break;
         }
         {
            SimNetObject *object = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( object == 0 )
            {
               Console->printf( "setFlybyCamera: \"%s\" is non-existent or non-net object", argv[1] );
               break;
            }
            SimCameraEasyEvent ev;
            ev.mode    = 4;
            ev.object0 = object;
            ev.cameraOffset.x = -6.0f;
            ev.cameraOffset.y = 40.0f;
            ev.cameraOffset.z = 2.0f;
            ev.objectOffset.x = 0.0f;
            ev.objectOffset.y = 0.0f;
            ev.objectOffset.z = 5.0f;
            if( argc > 2 )
               ev.cameraOffset.x = atof( argv[2] );
            if( argc > 3 )
               ev.cameraOffset.y = atof( argv[3] );
            if( argc > 4 )
               ev.cameraOffset.z = atof( argv[4] );
            if( argc > 5 )
               ev.objectOffset.x = atof( argv[5] );
            if( argc > 6 )
               ev.objectOffset.y = atof( argv[6] );
            if( argc > 7 )
               ev.objectOffset.z = atof( argv[7] );
            postCameraEasyEvent( manager, &ev );
         }
         break;

      //------------------------------------------------------------------ 36 setTowerCamera
      // Server ONLY.  Mode 5: one object; the camera position argv[2..4] (required), object
      // offset default (0, 0, 5) from argv[5..7].
      case Cmd_setTowerCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setTowerCamera: only on server" );
            break;
         }
         if( argc < 5 )
         {
            Console->printf( "setTowerCamera(object, cameraPositionX, Y, Z, [ objectOffsetX, Y, Z]" );
            break;
         }
         {
            SimNetObject *object = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( object == 0 )
            {
               Console->printf( "setTowerCamera: \"%s\" is non-existent or non-net object", argv[1] );
               break;
            }
            SimCameraEasyEvent ev;
            ev.mode    = 5;
            ev.object0 = object;
            float x = atof( argv[2] );
            float y = atof( argv[3] );
            float z = atof( argv[4] );
            ev.cameraOffset.x = x;
            ev.cameraOffset.y = y;
            ev.cameraOffset.z = z;
            ev.objectOffset.x = 0.0f;
            ev.objectOffset.y = 0.0f;
            ev.objectOffset.z = 5.0f;
            if( argc > 5 )
               ev.objectOffset.x = atof( argv[5] );
            if( argc > 6 )
               ev.objectOffset.y = atof( argv[6] );
            if( argc > 7 )
               ev.objectOffset.z = atof( argv[7] );
            postCameraEasyEvent( manager, &ev );
         }
         break;

      //------------------------------------------------------------------ 37 setPlayerCamera
      // Server ONLY.  Mode 6 and nothing else: no argument is read and no object is scoped.
      case Cmd_setPlayerCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setPlayerCamera: only on server" );
            break;
         }
         {
            SimCameraEasyEvent ev;
            ev.mode = 6;
            postCameraEasyEvent( manager, &ev );
         }
         break;

      case Cmd_setOrbitCamera:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "setOrbitCamera: only on server" );
            break;
         }
         if( argc < 2 )
         {
            Console->printf( "setOrbitCamera(object, [ distance, azimuthDegrees, incidenceDegrees ]) " );
            break;
         }
         {
            SimCameraOrbitEvent *ev = new SimCameraOrbitEvent;
            ev->target = dynamic_cast<SimNetObject *>( manager->findObject( argv[1] ) );
            if( ev->target == 0 )
            {
               Console->printf( "setOrbitCamera: \"%s\" is non-existent or non-net object", argv[1] );
               break;                                                          // the event is not freed
            }
            if( argc > 2 )
               ev->distance = atof( argv[2] );
            else
               ev->distance = 20.0f;
            if( argc > 3 )
               ev->azimuth = atof( argv[3] ) * SS_DEG_TO_RAD;
            else
               ev->azimuth = (float) M_PI;
            if( argc > 4 )
               ev->incidence = atof( argv[4] ) * SS_DEG_TO_RAD;
            else
               ev->incidence = 0.34906585f;
            ForceScopeHandler::find( manager )
               ->forceScope( ev->target, 30.0f );
            ev->time = manager->getCurrentTime() + 0.25f;
            ev->address.set( PlayerManagerId );
            manager->postEvent( ev, false );
         }
         break;

      case Cmd_cameraLockFocus:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "cameraLockFocus: only on server" );
            break;
         }
         if( argc < 2 )
         {
            Console->printf( "cameraLockFocus(on);" );
            break;
         }
         {
            bool on = true;
            if( argv[1][0] == 'f' || argv[1][0] == 'F' || argv[1][0] == '0' )
               on = false;
            PlayerManager *pm =
               PlayerManager::get( manager );
            for( PlayerRep **i = pm->playerReps.begin(); i != pm->playerReps.end(); i++ )
            {
               CameraLockFocusEvent *ev = new CameraLockFocusEvent;
               ev->lock = on;
               ev->flags.set( SimEvent::Guaranteed );
               ev->flags.set( SimEvent::Ordered );
               ev->address.set( 0x275, (*i)->id );
               manager->postCurrentEvent( ev );
            }
         }
         break;

      //------------------------------------------------------------------ 50 dumpDamage
      case Cmd_dumpDamage:
         if( argc != 2 )
         {
            Console->printf( "dumpDamage(%%vehicle)" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[1] );
            if( obj == 0 || !( obj->getType() & SimVehicleObjectType ) )
            {
               Console->printf( "dumpDamage(): \"%s\" is dead or doesn't exist", argv[1] );
               break;
            }
            CMDConsole *out = Console;
            ( (Vehicle *) obj )->esDamageRecord.printArmorAndShieldStatus( out, obj->getManager() );
         }
         break;

      case Cmd_getTargetId:
         if( argc != 2 )
         {
            Console->printf( "getTargetId(%%vehicle)" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[1] );
            if( obj == 0 || !( obj->getType() & SimVehicleObjectType ) )
            {
               Console->printf( "getTargetId(): \"%s\" is dead or doesn't exist", argv[1] );
               break;
            }
            Vehicle *veh = (Vehicle *) obj;
            if( veh->trackedTarget != 0 )
               sprintf( m_text, "%d", veh->trackedTarget->getId() );
            else
               m_text[0] = 0;
            return m_text;
         }

      //------------------------------------------------------------------ 51 getTerrainHeight
      // "-999" first; the usage message still returns it.  The SimTerrainId object is used as the
      // terrain without a cast, and the hit position's z is printed "%f".
      case Cmd_getTerrainHeight:
         sprintf( m_text, "-999" );
         if( argc != 3 )
         {
            Console->printf( "getTerrainHeight(x, y) returns a negative value if no terrain at x,y" );
         }
         else
         {
            SimTerrain *terrain = (SimTerrain *) manager->findObject( SimTerrainId );
            Point2F at( atof( argv[1] ), atof( argv[2] ) );
            CollisionSurface info;
            if( terrain != 0 && terrain->getSurfaceInfo( at, &info ) )
               sprintf( m_text, "%f", info.position.z );
         }
         return m_text;

      //------------------------------------------------------------------ 52 forceCommandPopup
      // Single player only (gSaveGameLoaded).  The client world's local player vehicle handles a
      // stack SimActionEvent with action IDACTION_GENERAL_COMMAND.
      case Cmd_forceCommandPopup:
         if( !gCampaignRoster.saveGameLoaded )
            break;
         {
            SimManager *client = SimGame::get()->getManager( SimGame::CLIENT );
            Vehicle *veh = findLocalPlayerVehicle( client );
            if( veh == 0 )
               break;
            SimActionEvent ev;
            ev.action = IDACTION_GENERAL_COMMAND;
            veh->handleInGameCommand( &ev );
         }
         break;

      case Cmd_cloneVehicle:
         if( argc != 2 )
         {
            Console->printf( "cloneVehicle(%%id), returns id of clone" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "cloneVehicle(): unable to find \"%s\"", argv[1] );
               break;
            }
            char fileName[ 32 ];   // the original frame holds 32 bytes here (the next object sits 16 lower than a 14-byte array would put it)
            strcpy( fileName, "temp\\temp.veh" );
            Persistent::Base::Error err = veh->fileStore( fileName, 0 );
            if( err != 0 )
            {
               console->printf( "cloneVehicle: \"%s\": ERROR WRITING", fileName );
               break;
            }
            Persistent::Base *loaded = Persistent::Base::fileLoad( fileName, &err );
            if( err != 0 )
            {
               console->printf( "cloneVehicle: \"%s\": ERROR READING", fileName );
               break;
            }
            Vehicle *clone = dynamic_cast<Vehicle *>( loaded );
            if( clone == 0 )
            {
               console->printf( "cloneVehicle: \"%s\": ERROR CONSTRUCTING", fileName );
               break;
            }
            SSMountTypeList typeList = veh->weaponArray->typeList;
            clone->weaponArray->setTypeList( &typeList );
            manager->addObject( clone );
            sprintf( m_text, "%d", clone->getId() );
            return m_text;
         }

      //------------------------------------------------------------------ 53 (no name)
      case Cmd_dataDump:
         {
            char fileName[ 128 ];
            if( argc > 1 )
               strcpy( fileName, argv[1] );
            else
               strcpy( fileName, "dataDump.txt" );
            FileWStream stream( fileName, true );
            if( stream.getStatus() != STRM_OK )
            {
               Console->printf( "error opening \"%s\"", fileName );
               break;
            }
            VectorPtr<VehicleDefinition *> *vehicles = &gSsVehicleDefinitions;
            char line[ 512 ];
            Int32 lines = 1;
            Int32 i;                                                           // the first two loops share it; the third has its own (one allocator entry more)
            sprintf( line, "Id\tDescription\tTech Level\r\n" );
            stream.write( strlen( line ), line );

            for( i = 0; i < vehicles->size(); i++, lines++ )
            {
               sprintf( line, "v.%d\t%s\t%d\r\n", (*vehicles)[ i ]->definitionId,
                        SimTagDictionary::getString( manager, (*vehicles)[ i ]->displayNameTag ),
                        (*vehicles)[ i ]->techLevel );
               stream.write( strlen( line ), line );
            }

            VectorPtr<SSWeaponTypeDefinition *> *weapons = &gSsWeaponTypes;
            for( i = 0; i < weapons->size(); i++, lines++ )
            {
               sprintf( line, "w.%d\t%s\t%d\r\n", (*weapons)[ i ]->weaponId,
                        SimTagDictionary::getString( manager, (*weapons)[ i ]->longNameTag ),
                        (*weapons)[ i ]->techLevel );
               stream.write( strlen( line ), line );
            }

            VectorPtr<SSComponent *> *components = &g_ssComponentEntries;
            for( Int32 i = 0; i < components->size(); i++, lines++ )
            {
               sprintf( line, "c.%d\t%s\t%d\r\n", (*components)[ i ]->key,
                        SimTagDictionary::getString( manager, (*components)[ i ]->secondLabelTag ),
                        (*components)[ i ]->maxAgg );
               stream.write( strlen( line ), line );
            }
            Console->printf( "%s: %d lines", fileName, lines );
         }
         break;

      //------------------------------------------------------------------ 55 localNavIgnoreObject
      // Single player only.
      case Cmd_localNavIgnoreObject:
         if( !gCampaignRoster.saveGameLoaded )
         {
            Console->printf( "ERROR --- localNavIgnoreObject: single player only" );
            break;
         }
         if( argc != 2 )
         {
            Console->printf( "localNavIgnoreObject(%object);" );
            break;
         }
         {
            SimObject *obj = manager->findObject( argv[1] );
            if( obj == 0 )
            {
               Console->printf( "ERROR --- localNavIgnoreObject: \"%s\" not found", argv[1] );
               break;
            }
            appendGlobalObject( obj );
         }
         break;

      case Cmd_getVehicleTechBase:
         if( argc != 2 )
         {
            Console->printf( "getVehicleTechBase(%vehicleId)" );
            break;
         }
         {
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            m_text[0] = 'O';
            m_text[1] = 0;
            if( veh != 0 && veh->vehicleDefinition != 0 )
            {
               switch( veh->vehicleDefinition->techMask )
               {
                  case TechCybrid: m_text[0] = 'C'; break;
                  case TechHuman: m_text[0] = 'H'; break;
                  case TechAdvanced: m_text[0] = 'M'; break;
                  case TechCommon: m_text[0] = 'A'; break;
               }
            }
            return m_text;
         }

      case Cmd_localNavIgnoreEverything:
         if( !gCampaignRoster.saveGameLoaded )
         {
            Console->printf( "ERROR --- localNavIgnoreEverything: single player only" );
            break;
         }
         if( argc != 3 )
         {
            Console->printf( "localNavIgnoreEverything(%object, t/f); causes %object to ignore all obsticles" );
            break;
         }
         {
            SimObject        *obj = manager->findObject( argv[1] );
            Vehicle *veh =
               dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "ERROR --- localNavIgnoreEverything: no vehicle \"%s\" found", argv[1] );
               break;
            }
            if( veh->taskController == 0 )
               break;
            char c = argv[2][0];
            if( c == 'f' || c == 'F' || c == '0' )
               veh->taskController->disabled = 0;
            else
               veh->taskController->disabled = 1;
            appendGlobalObject( obj );
         }
         break;

      case Cmd_violate:
         if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
         {
            Console->printf( "violate must be called from server" );
            break;
         }
         if( argc != 2 )
         {
            Console->printf( "violate(%vehicle); causes %vehicle to shutdown, lose ammo, and other bad stuff" );
            break;
         }
         {
            SimObject *object = manager->findObject( argv[1] );
            Vehicle *veh = dynamic_cast<Vehicle *>( manager->findObject( argv[1] ) );
            if( veh == 0 )
            {
               Console->printf( "ERROR --- VIOLATE only works on vehicles" );
               break;
            }
            veh->resetPartsAndSubsystems();
         }
         break;

      default:
         break;
   }
   return 0;
}

//---------------------------------------------------------------------------------------------
// The original init news HercPlugin and hands it to registerPlugin;
// EarthSiegeGame::init (main.cpp) now does the same in the same position, so the start-up hook
// ssRegisterSquadOrderCommands that stood in for it is gone. The plugin registers "order" with itself,
// as in the original, together with the other registered arms above.

static inline ForceScopeHandler *findForceScope( SimManager *m )
{
   return (ForceScopeHandler *) m->findObject( SimForceScopeHandlerId );
}

//@WRITTEN 0x004aa7b0 postCameraEasyEvent
void postCameraEasyEvent( SimManager *manager, const SimCameraEasyEvent *event )
{
   ForceScopeHandler *scope = findForceScope( manager );
   if( event->object0 )
      scope->forceScope( event->object0, 30.0f );
   if( event->object1 )
      scope->forceScope( event->object1, 30.0f );

   SimCameraEasyEvent *ev = new SimCameraEasyEvent;
   *ev = *event;
   ev->time = manager->getCurrentTime() + 0.25f;
   ev->address.set( PlayerManagerId );
   manager->postEvent( ev, false );
}
