
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>
#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them
#include <simResource.h>
#include <SimSetIterator.h>
#include <simTerrain.h>
#include <netGhostManager.h>
#include <soundFX.h>
#include <FearPlayerPSC.h>
#include <ssPlayerRep.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>
#include <ssHercQuery.h>
#include <ssTeamBalance.h>
#include <ssActionCoordinator.h>
#include <ssHudManager.h>
#include <simCameraEasy.h>
#include <cameraEvents.h>
#include <simCameraOrbit.h>
#include <esfObjectTypes.h>
#define SS_CAMERA_LABEL_LEFT_POSITION_FRACTION    0.1f
#define SS_CAMERA_LABEL_RIGHT_POSITION_FRACTION  0.9f
#define SS_CAMERA_LABEL_VERTICAL_POSITION_FRACTION 0.96f

float computeHeadingFromVector( const RMat3F *transform );
extern float gSSCameraFarPlaneOverride;

// The orbit camera's own constants.
#define SS_ORB_RADIUS           1.75f
#define SS_ORB_TARGET_MARGIN    0.5f
#define SS_ORB_MAX_INCIDENCE    (float) ( M_PI / 3.0 )   // 60 degrees
#define SS_ORB_WINDOW_ANGLE     (float) ( M_PI / 36.0 )  // 5 degrees

// Is this client recording a demo: not the server's PSC, its stream in record mode, and the
// demo-record flag set (the playback twin is PlayerPacketStreamClient::ssIsPlaybackView).
static inline bool isRecording( PlayerPacketStreamClient *p )
{
   return !p->ssIsServer() && p->getOwner()->getStreamMode() == Net::PacketStream::RecordMode
          && p->ssIsDemoRecordPending();
}

//---------------------------------------------------------------------------------------------
// The scaled axis sample, inlined three times by sampleAxes: the axis pointer lives in one register
// across the call and the multiply by its scale, the shape an inline function with a pointer
// parameter compiles to.
static inline float scaledSample( TimedTransition *axis )
{
   return ssAxisSample( axis ) * axis->sampleScale;
}

//---------------------------------------------------------------------------------------------
// The vector clear the module inlines eleven times: a z = y = x chain through a reference.
static inline void zeroVector( SSOrbitVector &v )
{
   v.x = v.y = v.z = 0.0f;
}

// The exact component compare writeDemoState makes of three of its four vectors (the stored copy is
// taken into a local first, then three compares). Each caller assigns the stored vector into its own
// local inside the call's argument list, which reproduces the field-wise copy (a by-value Point3F
// parameter copies through an address register instead).
static inline bool sameVector( const SSOrbitVector &a, const SSOrbitVector &b )
{
   return a.x == b.x && a.y == b.y && a.z == b.z;
}

// SimCollideable, the sphere image, the three axes and the action-map Resource; then the body.
// The object id is preset to the PlayerManager's address (the killed-by event carries it), the
// base's Ghostable bit is cleared and its type zeroed.  The distance axis is configured and copied
// into the other two by the implicit assignment.
// The two copies decide the registers: each inline temporary of SSControlAxisMode::operator= (the
// BitSet32 conversion and assignment of its flags among them) is a register candidate, and beside them
// &distanceAxis gets no register, so the address is recomputed at each of its seven uses.
//@WRITTEN 0x004048fc SimCameraOrbit::SimCameraOrbit
SimCameraOrbit::SimCameraOrbit()
{
   id = 0x278;
   mounted = 0;
   orbitChanged = 0;
   target = 0;
   netFlags.clear( Ghostable );
   targetOffset.set( 0.0f, 0.0f, 4.0f );
   zeroVector( axisRates );
   zeroVector( clearedRates );
   zeroVector( orbitRates );
   orbit.x = 20.0f;
   orbit.y = (float) M_PI;
   orbit.z = 0.0f;

   distanceAxis.initModeFlags( false, 1.0f, 1.0f );
   distanceAxis.setMode2Vector( true, 0.0f, 0.0f, 0.0f );
   distanceAxis.setMode1Vector( true, 0.0f, 0.0f, 0.0f );
   distanceAxis.setMode0Vector( true, 0.0f, 0.0f, 2.0f );
   azimuthAxis   = distanceAxis;
   incidenceAxis = distanceAxis;

   watched = 0;
   zero3c8 = 0;
   collisionMask = 0x3200;
   type = 0;
   collisionImage.radius = SS_ORB_RADIUS;
   collisionImage.center.set( 0.0f, 0.0f, 0.0f );
   boundingBox.fMin.set( -SS_ORB_RADIUS, -SS_ORB_RADIUS, -SS_ORB_RADIUS );
   boundingBox.fMax.set( +SS_ORB_RADIUS, +SS_ORB_RADIUS, +SS_ORB_RADIUS );
   memset( &demo, 0, sizeof( demo ) );
   pitchZooms   = 0;
   azimuthLatch = 0;
   playbackView = 0;
   targetTransform.identity();
   killerName[ 0 ] = 0;
   lockPending = 0;
   lockTarget = 0;
   zeroVector( lockOrbit );
   psc = 0;
}

//---------------------------------------------------------------------------------------------
// The default orbit: 20 units out, behind (pi), level.  Its one caller is the herc's
// onAdd.
//@WRITTEN 0x00404d18 SimCameraOrbit::resetOrbit
void SimCameraOrbit::resetOrbit()
{
   orbit.x = 20.0f;
   orbit.y = (float) M_PI;
   orbit.z = 0.0f;
}

// The Resource (unlock), the sphere image, then ~SimCollideable.
//@WRITTEN 0x00404d38 SimCameraOrbit::~SimCameraOrbit
SimCameraOrbit::~SimCameraOrbit()
{
}

//---------------------------------------------------------------------------------------------
// The two HUD labels under the orbit view: label 0 names the target -- "<tag 0x20030>
// <name>", with the killer's name or tag 0x20034 when the target is dead -- and label 1 the orbit
// mode.  The strings are built
// as in the original; the HUD calls that show them are owed (the banner).
// The bool accessors the original routine materialises before each branch, each returning a normalised bool.
static inline bool isAlive( Vehicle *v ) { return !( v->destructionState != 0 || v->previewMode != 0 ); }
// The saved-game flag as the bool the original loop loads.
static inline bool saveLoaded() { return gCampaignRoster.saveGameLoaded != 0; }

//@WRITTEN 0x00404d90 SimCameraOrbit::updateHudLabelText
void SimCameraOrbit::updateHudLabelText()
{
   SimGui::HudManager *hud = SimGui::HudManager::get();
   if( hud == 0 || target == 0 || hud->isRemoved() )
      return;

   char name[ 128 ];
   char text[ 128 ];

   if( lockPending )
   {
      hud->setCameraLabelVisible( SS_HUD_TARGET_CAMERA_LABEL, false );
      hud->setCameraLabelVisible( SS_HUD_ORBIT_MODE_CAMERA_LABEL, false );
      return;
   }

   BitSet32 type = ( (Vehicle *) target )->getType();
   if( type & SSVehicleLikeObjectTypes )
   {
      Vehicle *v = (Vehicle *) target;
      if( v->isLocallyOwned() )
      {
         if( isAlive( v ) )
            killerName[ 0 ] = 0;
         sprintf( name, "%s", SimTagDictionary::getString( IDSTR_ORBITCAM_YOU ) );
      }
      else
         sprintf( name, "%s", v->getDisplayName( -1 ) );

      if( isAlive( v ) )
         sprintf( text, "%s %s", SimTagDictionary::getString( IDSTR_ORBITCAM_VEHICLE_COLON ), name );
      else if( v->isLocallyOwned() && strlen( killerName ) )
         sprintf( text, "%s %s (%s %s)", SimTagDictionary::getString( IDSTR_ORBITCAM_VEHICLE_COLON ), name,
                  SimTagDictionary::getString( IDSTR_ORBITCAM_KILLED_BY ), killerName );
      else
         sprintf( text, "%s %s (%s)", SimTagDictionary::getString( IDSTR_ORBITCAM_VEHICLE_COLON ), name,
                  SimTagDictionary::getString( IDSTR_ORBITCAM_DEAD ) );
      hud->setCameraLabelPositionFraction( SS_HUD_TARGET_CAMERA_LABEL,
         Point2F( SS_CAMERA_LABEL_LEFT_POSITION_FRACTION, SS_CAMERA_LABEL_VERTICAL_POSITION_FRACTION ) );
      hud->setCameraLabelText( SS_HUD_TARGET_CAMERA_LABEL, text );
      hud->setCameraLabelVisible( SS_HUD_TARGET_CAMERA_LABEL, true );
   }
   else
   {
      hud->setCameraLabelVisible( SS_HUD_TARGET_CAMERA_LABEL, false );
   }
   hud->setCameraLabelPositionFraction( SS_HUD_ORBIT_MODE_CAMERA_LABEL,
      Point2F( SS_CAMERA_LABEL_RIGHT_POSITION_FRACTION, SS_CAMERA_LABEL_VERTICAL_POSITION_FRACTION ) );

   if( findHudObject( manager )->getOrbitActionMapActive() == 1 )
      sprintf( name, "%s", SimTagDictionary::getString( IDSTR_ORBITCAM_CAMERA ) );
   else
      sprintf( name, "%s", SimTagDictionary::getString( IDSTR_ORBITCAM_VEHICLE_NOCOLON ) );
   sprintf( text, "%s %s", SimTagDictionary::getString( IDSTR_ORBITCAM_CONTROL ), name );
   hud->setCameraLabelText( SS_HUD_ORBIT_MODE_CAMERA_LABEL, text );
   hud->setCameraLabelVisible( SS_HUD_ORBIT_MODE_CAMERA_LABEL, true );
}

//---------------------------------------------------------------------------------------------
// Target the object and take the given orbit.  With $lockOrbit (default true) and a
// SimMovement target the azimuth is made relative to the target's heading; it is then wrapped into
// [-pi, pi] once, and every rate is stopped.
//@WRITTEN 0x00405070 SimCameraOrbit::setOrbit
void SimCameraOrbit::setOrbit( SimObject *object, float dist, float azim, float incid )
{
   setTarget( object );
   orbit.x = dist;
   orbit.y = azim;
   orbit.z = incid;
   SimMovement *m = dynamic_cast<SimMovement *>( object );
   if( m && Console->getBoolVariable( "lockOrbit", true ) )
      orbit.y -= computeHeadingFromVector( &m->transform );
   if( orbit.y > M_PI )
      orbit.y -= 2.0 * M_PI;
   else if( orbit.y < -M_PI )
      orbit.y += 2.0 * M_PI;
   zeroVector( axisRates );
   zeroVector( orbitRates );
   zeroVector( axisRates );
   orbitChanged = 1;
}

//---------------------------------------------------------------------------------------------
// Unknown events answer false; the parent is not asked.  The killed-by event's name is
// kept for the target label and also answers false.
//@WRITTEN 0x0040519c SimCameraOrbit::processEvent
bool SimCameraOrbit::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimActionEventType:
         return onActionEvent( (const SimActionEvent *) event );

      case SimCameraOrbitEventType:
         return onOrbitEvent( event );

      case SimCameraOrbitKilledByEventType:
         strcpy( killerName, ( (const SimCameraOrbitKilledByEvent *) event )->name );
         break;

      case SimCameraMountEventType:
         if( target == 0 )
            setTarget( 0 );
         if( !mounted )
         {
            restartAxes();
            loadActionMap();
            mounted = 1;
         }
         if( target == 0 )
            setTarget( 0 );
         Console->setVariable( "Camera", getName() );
         if( !gCampaignRoster.saveGameLoaded )
         {
            SimGui::HudManager::get()->setViewportFlags( true, true );
         }
         else if( !playbackView )
         {
            SimGui::HudManager::get()->setViewportFlags( true, false );
         }
         return true;

      case SimCameraUnmountEventType:
         if( mounted )
         {
            if( actionMap.operator bool() )
               SimActionHandler::find( manager )->pop( this, actionMap );
            mounted = 0;
            SimGui::HudManager *hud = SimGui::HudManager::get();
            hud->setCameraLabelVisible( SS_HUD_TARGET_CAMERA_LABEL, false );
            hud->setCameraLabelVisible( SS_HUD_ORBIT_MODE_CAMERA_LABEL, false );
         }
         if( lockPending )
         {
            // stable build: target and lockTarget share one delete-notify link;
            // when they are the same object setOrbit's setTarget returns early, and 1.004's clear left the
            // current target unlinked.
            if( lockTarget != target )
               clearNotify( lockTarget );
#line 284
            setOrbit( lockTarget, lockOrbit.x, lockOrbit.y, lockOrbit.z );
            lockPending = 0;
            lockTarget = 0;
         }
         return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// Joins the camera-mount set (0x17), takes an id when the preset one was cleared,
// enters the root container, starts its clock, reads $SimCameraOrbit::maxDist (default 200) and
// keeps the PlayerPacketStreamClient (0x27c) with no notify link; a playback client's camera is a playback view.
//@WRITTEN 0x00405380 SimCameraOrbit::onAdd
bool SimCameraOrbit::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   addToSet( SimCameraMountSetId );
   if( id == 0 )
      manager->assignId( this, 0 );
   SimContainer *root = 0;
   root = findObject( manager, SimRootContainerId, root );
   root->addObject( this );
   lastTime = manager->getCurrentTime();
   maxDistance = Console->getFloatVariable( "SimCameraOrbit::maxDist", 200.0f );
   minDistance = 0.0f;
   psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( psc )
      playbackView = psc->ssIsPlaybackView();
   return true;
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00405440 SimCameraOrbit::onRemove
void SimCameraOrbit::onRemove()
{
   if( target )
      clearNotify( target );
   if( watched )
      clearNotify( watched );
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// The target going away restores a saved orbit (and its target) or moves to the next
// ghost; the parent is not told.
//@WRITTEN 0x00405474 SimCameraOrbit::onDeleteNotify
void SimCameraOrbit::onDeleteNotify( SimObject *object )
{
   if( object == target )
   {
      target = 0;
      if( !isRemoved() )
      {
         if( lockPending )
         {
            clearNotify( lockTarget );
            setOrbit( lockTarget, lockOrbit.x, lockOrbit.y, lockOrbit.z );
            lockPending = 0;
            lockTarget = 0;
         }
         else
            cycleTarget( 1 );
      }
   }
   if( object == watched )
      watched = 0;
   if( lockPending && object == lockTarget )
   {
      lockPending = 0;
      lockTarget = 0;
   }
}

//---------------------------------------------------------------------------------------------
// Ignored while a saved orbit is pending.
//@WRITTEN 0x00405524 SimCameraOrbit::onActionEvent
bool SimCameraOrbit::onActionEvent( const SimActionEvent *ev )
{
   if( lockPending )
      return false;

   switch( ev->action )
   {
      case IDACTION_MOVE_Y:
      case IDACTION_SPEED:
         if( !pitchZooms )
            distanceAxis.applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_YAW:
         if( ev->fValue > 0.05f || ev->fValue < -0.05f )
            azimuthLatch = 0;
         if( !azimuthLatch )
            azimuthAxis.applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_ROLL:
         if( ev->fValue > 0.05f || ev->fValue < -0.05f )
            azimuthLatch = 1;
         if( azimuthLatch )
            azimuthAxis.applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_PITCH:
         if( pitchZooms )
            distanceAxis.applyClampedAxisValue( ev->device, -ev->fValue );
         else
            incidenceAxis.applyClampedAxisValue( ev->device, ev->fValue );
         break;

      case IDACTION_LOOK_X:
      case IDACTION_LOOK_X + 1:
      {
         PlayerManager *pm = (PlayerManager *) manager->findObject( PlayerManagerId );
         Vehicle *v = dynamic_cast<Vehicle *>( target );
         if( pm && v )
         {
            PlayerRep *rep = pm->findEntryById( v->ownerClientId );
            if( rep )
               Console->printf( "%s", rep->name );
            else
               Console->printf( "" );
         }
         break;
      }

      case IDACTION_PREV:
         cycleTarget( -1 );
         break;

      case IDACTION_NEXT:
         cycleTarget( 1 );
         break;

      case IDACTION_ZOOM_MODE:
         if( ev->fValue == 0.0f )
         {
            pitchZooms = 0;
            distanceAxis.start( 0.0f, 0.25f );
         }
         else
         {
            pitchZooms = 1;
            incidenceAxis.start( 0.0f, 0.25f );
         }
         break;

      default:
         return false;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// The three axes ease toward the eye: azimuth 0.1, distance 0.06, incidence 0.02.
// Called by the vehicle's eye code.
//@WRITTEN 0x00405784 SimCameraOrbit::startAxisTransitions
void SimCameraOrbit::startAxisTransitions()
{
   azimuthAxis.start( 0.1f, 0.25f );
   distanceAxis.start( 0.06f, 0.25f );
   incidenceAxis.start( 0.02f, 0.25f );
}

//---------------------------------------------------------------------------------------------
// Every rate stopped, each axis reset and restarted toward 0, and the clock restarted.
//@WRITTEN 0x004057c8 SimCameraOrbit::restartAxes
void SimCameraOrbit::restartAxes()
{
   zeroVector( orbitRates );
   zeroVector( clearedRates );
   distanceAxis.resetTimedTransition();
   distanceAxis.start( 0.0f, 0.25f );
   azimuthAxis.resetTimedTransition();
   azimuthAxis.start( 0.0f, 0.25f );
   incidenceAxis.resetTimedTransition();
   incidenceAxis.start( 0.0f, 0.25f );
   lastTime = manager->getCurrentTime();
}

//---------------------------------------------------------------------------------------------
// The camera and transform queries go to their handlers; the collision-image query
// answers the one sphere at the transform; the image-transform query answers the transform.
//@WRITTEN 0x0040585c SimCameraOrbit::processQuery
bool SimCameraOrbit::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimCameraQueryType:
         return onCameraQuery( (SimCameraQuery *) query );
      case SimObjectTransformQueryType:
         return onTransformQuery( (SimObjectTransformQuery *) query );
      case SimCollisionImageQueryType:
      {
         SimCollisionImageQuery *qp = (SimCollisionImageQuery *) query;
         qp->count = 1;
         qp->image[ 0 ] = &collisionImage;
         collisionImage.transform = getTransform();
         return true;
      }
      case SimImageTransformQueryType:
      {
         SimImageTransformQuery *qp = (SimImageTransformQuery *) query;
         qp->transform = getTransform();
         return true;
      }
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// The camera query drives the camera: the HUD labels, the orbit update, then fov 0.8,
// near 0.4, far (the override when > 0, else 1e7) and the transform; the coordinator's fade is
// applied and the sound listener follows with no velocity.
//@WRITTEN 0x004058c8 SimCameraOrbit::onCameraQuery
bool SimCameraOrbit::onCameraQuery( SimCameraQuery *query )
{
   updateHudLabelText();
   update();
   query->cameraInfo.fov       = 0.8f;
   query->cameraInfo.nearPlane = 0.4f;
   query->cameraInfo.farPlane  = ( gSSCameraFarPlaneOverride > 0.0f )
                                 ? gSSCameraFarPlaneOverride
                                 : 1.0e7f;
   query->cameraInfo.tmat = getTransform();
   findHudObject( manager )->refreshCanvasGeometry( &query->cameraInfo );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
      sfx->setListenerTransform( query->cameraInfo.tmat, Point3F( 0.0f, 0.0f, 0.0f ) );
   return true;
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00405978 SimCameraOrbit::onTransformQuery
bool SimCameraOrbit::onTransformQuery( SimObjectTransformQuery *query )
{
   query->tmat = getTransform();
   return true;
}

//---------------------------------------------------------------------------------------------
// No caller in the image.
//@WRITTEN 0x00405990 clampSymmetric
void clampSymmetric( float *v, float limit )
{
   if( *v > limit )
      *v = limit;
   else if( -limit > *v )
      *v = -limit;
}

//@WRITTEN 0x004059c0 SimCameraOrbit::sampleAxes
void SimCameraOrbit::sampleAxes()
{
   axisRates.x = scaledSample( &distanceAxis );
   axisRates.y = scaledSample( &azimuthAxis );
   axisRates.z = scaledSample( &incidenceAxis );
}

//---------------------------------------------------------------------------------------------
// The frame: the clock, the axes (unless a recording client is replaying them), the
// target's transform, the rates (distance x75, azimuth x1.5 x pi/2, incidence x pi/2), the camera
// transform; kept 1.75 above the ground (the incidence recomputed), and on a blocked move pulled
// in along the line of sight to the target.
//@WRITTEN 0x00405a0c SimCameraOrbit::update
void SimCameraOrbit::update()
{
   float now = manager->getCurrentTime();
   float dt = now - lastTime;
   lastTime = now;

   bool recording = psc != 0 && isRecording( psc );
   if( !recording || gSSFreeCameraFlag )
      sampleAxes();

   if( IsZero( dt ) )
      return;

   SimObjectTransformQuery query;
   if( target == 0 )
      cycleTarget( 1 );
   if( target )
   {
      target->processQuery( &query );
      targetPosition = query.tmat.p;
      targetTransform = query.tmat;
   }
   else
      query.tmat = targetTransform;

   orbitRates.x = axisRates.x * 75.0f;
   orbitRates.y = 1.5f * axisRates.y * M_PI_2;
   orbitRates.z = axisRates.z * M_PI_2;

   TMat3F cam;
   buildTransform( &cam, dt, query );

   float ground;
   if( findGroundHeight( cam.p, &ground ) )
   {
      ground = ground + 1.0f;
      if( !( cam.p.z - SS_ORB_RADIUS > ground ) )
      {
         cam.p.z = ground + SS_ORB_RADIUS;
         cam.flags |= TMat3F::Matrix_HasTranslation;
         float len = m_dist( cam.p, targetPosition );
         if( len > 0.0f )
         {
            float s = ( cam.p.z - ( targetPosition.z + targetOffset.z ) ) / len;
            if( s < -1.0f )
               s = -1.0f;
            if( s > 1.0f )
               s = 1.0f;
            orbit.z = m_asin( s );
         }
         if( orbitRates.z < 0.0f )
         {
            orbitRates.z = 0.0f;
            clearedRates.z = 0.0f;
         }
         if( axisRates.z < 0.0f )
            incidenceAxis.start( 0.0f, 0.25f );
      }
   }

   SimCollisionInfoList list;
   if( !setPosition( cam, &list ) )
   {
      SimCollisionInfo info;
      SimContainerQuery q;
      q.id = target ? target->getId() : -1;
      q.type = (UInt32) -1;
      q.mask = 0x3200;
      q.box.fMin = query.tmat.p + targetOffset;
      q.box.fMax = cam.p;
      Point3F dir = q.box.fMax - q.box.fMin;
      dir.normalize();
      dir *= SS_ORB_RADIUS;
      q.box.fMax += dir;
      SimContainer *root = 0;
      root = findObject( manager, SimRootContainerId, root );
      if( root->findLOS( q, &info ) )
      {
         Point3F hit;
         m_mul( info.surfaces[ 0 ].position, info.surfaces.tWorld, &hit );
         hit -= dir;
         cam.p = hit;
         orbit.x = m_dist( q.box.fMin, cam.p );
      }
      setPosition( cam, 0, true );
   }
}

//---------------------------------------------------------------------------------------------
// No caller in the image: put the transform at the first thing on
// the line of sight from `from` to it (any object type mask 6), pulled back 2.1 radii toward `from`,
// and make the distance the distance to `from`.  The rates are stopped first.
//@WRITTEN 0x004061b0 SimCameraOrbit::placeAtLineOfSight
void SimCameraOrbit::placeAtLineOfSight( TMat3F *tmat, const Point3F *from )
{
   zeroVector( orbitRates );
   SimCollisionInfo info;
   SimContainerQuery query;
   query.id = -1;
   query.type = (UInt32) -1;
   query.mask = 6;
   query.box.fMin = *from;
   query.box.fMax = tmat->p;
   SimContainer *root = 0;
   root = findObject( manager, SimRootContainerId, root );
   Point3F pos = tmat->p;
   if( root->findLOS( query, &info ) )
      m_mul( info.surfaces[ 0 ].position, info.surfaces.tWorld, &pos );
   Point3F dir = *from;
   dir -= tmat->p;
   dir.normalize();
   dir *= SS_ORB_RADIUS * 2.1f;
   tmat->p = pos;
   tmat->postTranslate( dir );
   setPosition( *tmat, 0, true );
   orbit.x = m_distf( tmat->p, *from );
}

//---------------------------------------------------------------------------------------------
// Advance the orbit by the rates (the distance clamped to [min, max] and the incidence
// to 60 degrees, each stopping its rate) and build the camera: at the target offset, backed off by
// the distance, pitched down by the incidence, turned by the azimuth -- relative to the target's
// heading under $lockOrbit -- and moved to the target.  The query is taken BY value (`ret 0x48`).
//
//@WRITTEN 0x004064a4 SimCameraOrbit::buildTransform
void SimCameraOrbit::buildTransform( TMat3F *out, float dt, SimObjectTransformQuery query )
{
   orbit.x += orbitRates.x * dt;
   if( orbit.x > maxDistance )
   {
      orbit.x = maxDistance;
      orbitRates.x = 0.0f;
   }
   if( orbit.x < minDistance )
   {
      orbit.x = minDistance;
      orbitRates.x = 0.0f;
   }
   orbit.y += orbitRates.y * dt;
   orbit.z += orbitRates.z * dt;
   if( orbit.z > SS_ORB_MAX_INCIDENCE )
   {
      orbit.z = SS_ORB_MAX_INCIDENCE;
      orbitRates.z = 0.0f;
   }

   out->set( EulerF( 0.0f, 0.0f, 0.0f ), targetOffset );
   out->postTranslate( Point3F( 0.0f, -orbit.x, 0.0f ) );
   out->postRotateX( -orbit.z );
   if( Console->getBoolVariable( "lockOrbit", true ) )
      out->postRotateZ( computeHeadingFromVector( &query.tmat ) + orbit.y );
   else
      out->postRotateZ( orbit.y );
   out->postTranslate( query.tmat.p );
}

//---------------------------------------------------------------------------------------------
// readDemoRecord's three calls: *v kept within `window` of `center`.
//@WRITTEN 0x00406870 clampOrbitWindow
static void clampOrbitWindow( float *v, float center, float window )
{
   if( *v > center )
   {
      if( *v - center > window )
         *v = center + window;
   }
   else if( *v - center < -window )
      *v = center - window;
}

//---------------------------------------------------------------------------------------------
// The tag-5 demo record: a mask byte, then
// only what changed since the last record -- the target's ghost index, the target offset (to
// 1e-6), the axis rates, the orbit rates and the orbit (exactly).
//@WRITTEN 0x004068b4 SimCameraOrbit::writeDemoState
void SimCameraOrbit::writeDemoState( StreamIO *stream )
{
   sampleAxes();
   SSOrbitVector axisRatesThen;
   SSOrbitVector orbitRatesThen;
   SSOrbitVector orbitThen;
   UInt8 mask = 0;
   SimNetObject *t = (SimNetObject *) target;
   Int32 netIndex = t ? t->getNetIndex() : 0;
   if( netIndex != demo.netIndex && netIndex != -1 )
   {
      mask |= 0x01;
      demo.netIndex = netIndex;
   }
   if( targetOffset != demo.targetOffset )
   {
      mask |= 0x02;
      demo.targetOffset = targetOffset;
   }
   if( !sameVector( axisRates, axisRatesThen = demo.axisRates ) )
   {
      mask |= 0x04;
      demo.axisRates = axisRates;
   }
   if( !sameVector( orbitRates, orbitRatesThen = demo.orbitRates ) )
   {
      mask |= 0x08;
      demo.orbitRates = orbitRates;
   }
   if( !sameVector( orbit, orbitThen = demo.orbit ) )
   {
      mask |= 0x10;
      demo.orbit = orbit;
   }
   stream->write( mask );
   if( mask & 0x01 )
      stream->write( netIndex );
   if( mask & 0x02 )
      stream->write( 0xc, &targetOffset );
   if( mask & 0x04 )
      stream->write( 0xc, &axisRates );
   if( mask & 0x08 )
      stream->write( 0xc, &orbitRates );
   if( mask & 0x10 )
      stream->write( 0xc, &orbit );
}

//---------------------------------------------------------------------------------------------
// The tag-5 demo reader.  Under the free
// camera the record goes into the demo block and is marked pending; otherwise a pending record's
// target and orbit are applied first, then this record: the ghost index (1..0x3ff, else no target),
// the offset and rates as read, and the orbit only nudged to within 5 units / 5 degrees of it.
//
//@WRITTEN 0x00406bdc SimCameraOrbit::readDemoRecord
void SimCameraOrbit::readDemoRecord( StreamIO *stream )
{
   UInt8 mask;
   stream->read( 1, &mask );
   if( gSSFreeCameraFlag )
   {
      demo.pending = 1;
      if( mask & 0x01 )
         stream->read( &demo.netIndex );
      if( mask & 0x02 )
         stream->read( 0xc, &demo.targetOffset );
      if( mask & 0x04 )
         stream->read( 0xc, &demo.axisRates );
      if( mask & 0x08 )
         stream->read( 0xc, &demo.orbitRates );
      if( mask & 0x10 )
         stream->read( 0xc, &demo.orbit );
      return;
   }

   if( demo.pending )
   {
      Net::GhostManager *gm = (Net::GhostManager *) manager->findObject( GhostManagerId );
      setTarget( gm->resolveGhost( demo.netIndex ) );
      orbit = demo.orbit;
   }
   demo.pending = 0;
   if( mask & 0x01 )
   {
      Int32 index;
      stream->read( 4, &index );
      if( index <= 0 || index > 0x3ff )
         setTarget( 0 );
      else
      {
         Net::GhostManager *gm = (Net::GhostManager *) manager->findObject( GhostManagerId );
         setTarget( gm->resolveGhost( index ) );
      }
   }
   if( mask & 0x02 )
      stream->read( 0xc, &targetOffset );
   if( mask & 0x04 )
      stream->read( 0xc, &axisRates );
   if( mask & 0x08 )
      stream->read( 0xc, &orbitRates );
   if( mask & 0x10 )
   {
      Point3F o;
      stream->read( 0xc, &o );
      clampOrbitWindow( &orbit.x, o.x, 5.0f );
      clampOrbitWindow( &orbit.y, o.y, SS_ORB_WINDOW_ANGLE );
      clampOrbitWindow( &orbit.z, o.z, SS_ORB_WINDOW_ANGLE );
   }
}

//---------------------------------------------------------------------------------------------
// The terrain's surface height under a point: object 8 (SimTerrainId) with NO cast,
// getSurfaceInfo at the point, the surface's position.z.
//@WRITTEN 0x00406de0 SimCameraOrbit::getTerrainHeight
bool SimCameraOrbit::getTerrainHeight( const Point2F &pos, float *height )
{
   CollisionSurface info;
   SimTerrain *terrain = (SimTerrain *) manager->findObject( SimTerrainId );
   if( terrain && terrain->getSurfaceInfo( pos, &info ) )
   {
      *height = info.position.z;
      return true;
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// The ground under a point: a line of sight from it (box min) straight down to z = -999 (box max) against
// type mask 0x2000 and the terrain's own height.  A hit answers the hit's z (as in the original, the hit wins
// both arms of the comparison with the terrain); no hit answers the terrain height when there is one.
//@WRITTEN 0x00406e1c SimCameraOrbit::findGroundHeight
bool SimCameraOrbit::findGroundHeight( const Point3F &pos, float *height )
{
   float terrainHeight;
   bool onTerrain = getTerrainHeight( (const Point2F &) pos, &terrainHeight );
   SimCollisionInfo info;
   SimContainerQuery query;
   query.id = -1;
   query.type = (UInt32) -1;
   query.mask = 0x2000;
   query.box.fMax.set( pos.x, pos.y, -999.0f );
   query.box.fMin.set( pos.x, pos.y, pos.z );
   SimContainer *root = 0;
   root = findObject( manager, SimRootContainerId, root );
   *height = -1.0e30f;
   if( root->findLOS( query, &info ) )
   {
      Point3F hit;
      m_mul( info.surfaces[ 0 ].position, info.surfaces.tWorld, &hit );
      if( !onTerrain || terrainHeight > hit.z )
         *height = hit.z;
      else
         *height = ( terrainHeight > hit.z ) ? terrainHeight : hit.z;
      return true;
   }
   else if( onTerrain )
   {
      *height = terrainHeight;
      return true;
   }
   return false;
}

// Loads "cameraOrbit.sae" once and pushes it on the action handler with this object; then sets the
// coordinator's orbit-mode flag (the HUD's orbit-mode label reads it).
//@WRITTEN 0x00406fa4 SimCameraOrbit::loadActionMap
void SimCameraOrbit::loadActionMap()
{
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "cameraOrbit.sae", true );
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->push( this, actionMap );
   findHudObject( manager )->orbitActionMapActive = 1;
}

// Takes the object as the target (notify-linked).  With no object, or a removed one: the first
// live locally controlled Vehicle in the manager, else the first live Vehicle, else nothing.  Then
// the target query sizes the orbit: the minimum distance 1.75 + r + 0.5 and the target offset's z
// from the answering vehicle's shape record, or 5.0 for both.
//@WRITTEN 0x00407070 SimCameraOrbit::setTarget
void SimCameraOrbit::setTarget( SimObject *object )
{
   if( object == target && object )
      return;
   // stable build: the saved lockTarget shares this link (one per object).
   // 1.004 dropped it when a second and third SimCameraOrbitEvent arrived while lockPending (onOrbitEvent's
   // setOrbit -> setTarget onto lockTarget, then away from it; NEXT/PREV cannot: onActionEvent is ignored
   // while lockPending), or when setTarget(0)'s fallback chose lockTarget; lockTarget was then freed unseen
   // and read on unmount (clearNotify + setOrbit on it). Keep the link while lockTarget holds it.
   if( target && !( lockPending && target == lockTarget ) )
#line 910
      clearNotify( target );
   if( object && !object->isRemoved() )
   {
      deleteNotify( object );
      target = object;
   }
   else
   {
      target = 0;
      SimSetIterator i( manager );
      for( ; *i; ++i )
      {
         Vehicle *v = dynamic_cast<Vehicle *>( *i );
         if( v && !v->isRemoved() && v->isLocallyOwned() )
         {
            target = v;
            deleteNotify( target );
            break;
         }
      }
      if( target == 0 )
      {
         SimSetIterator j( manager );
         for( ; *j; ++j )
         {
            Vehicle *v = dynamic_cast<Vehicle *>( *j );
            if( v && !v->isRemoved() )
            {
               target = v;
               deleteNotify( target );
               break;
            }
         }
      }
      if( target == 0 )
         return;
   }

   SSTargetQueryReply q;
   q.type          = SS_QUERY_TARGET;
   q.teamMask      = 0;
   q.definitionBase = 0;
   q.displayText    = 0;
   if( target->processQuery( &q ) && q.shapeInstance )
   {
      targetOffset.z = q.shapeInstance->getShape().fCenter.z;
      minDistance = SS_ORB_RADIUS + q.shapeInstance->getShape().fRadius + SS_ORB_TARGET_MARGIN;
   }
   else
   {
      targetOffset.z = 5.0f;
      minDistance = 5.0f;
   }
}

//---------------------------------------------------------------------------------------------
// An empty body; its one caller is HercPlugin's console callback.
//@WRITTEN 0x004072e4 orbitCameraIgnoreSetTarget
void orbitCameraIgnoreSetTarget( SimObject *, SimObject * )
{
}

//---------------------------------------------------------------------------------------------
// The next target in the "GhostGroup" set after the current one, wrapping once: a
// vehicle (type bits 0x4200) on a team the local player's rep can see (or any team, 0xf, when teams
// are off and the player controls nothing alive), or in a saved game one that is a preview or
// locally controlled.  The player's own live vehicle is taken first when there is no target.  A
// playback client does nothing.  The direction argument is not read (the register is overwritten
// at once), so previous and next both step forward, as in the original.
//@WRITTEN 0x004072e8 SimCameraOrbit::cycleTarget
void SimCameraOrbit::cycleTarget( Int32 )
{
   SimSet *group = (SimSet *) manager->findObject( "GhostGroup" );
   if( group == 0 )
      return;
   PlayerPacketStreamClient *p = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( p->ssIsPlaybackView() )
      return;
   if( group->size() == 0 )
      return;

   SimObject *own = p->ssGetControlObject();
   if( target == 0 && own )
   {
      setTarget( own );
      return;
   }

   Int32 teamMask;
   if( !gCampaignRoster.saveGameLoaded )
   {
      PlayerManager *pm = (PlayerManager *) manager->findObject( PlayerManagerId );
      PlayerRep *rep = pm->findEntryById( manager->getId() );
      if( rep == 0 )
         return;
      teamMask = rep->team;
      if( !gServerSettings.teamsEnabled )
      {
         if( own && isAlive( (Vehicle *) own ) )
         {
            setTarget( own );
            return;
         }
         teamMask = 0xf;
      }
   }

   Int32 start = 0, i;
   for( i = 0; i < group->size(); i++ )
      if( ( *group )[ i ] == target )
      {
         start = i;
         break;
      }
   while( ++i != start )
   {
      if( i >= group->size() )
      {
         if( start == 0 )
            return;
         i = 0;
      }
      Vehicle *v = (Vehicle *) ( *group )[ i ];
      if( !( v->getType().mask() & 0x4200 ) )
         continue;
      if( !saveLoaded() )
      {
         if( v->team & teamMask )
         {
            setTarget( v );
            return;
         }
      }
      else if( v->isCampaignSquadMate || v->isLocallyOwned() )
      {
         setTarget( v );
         return;
      }
   }
}

//---------------------------------------------------------------------------------------------
// SimCameraOrbitEvent (0x445), delivered by its unpack to this object.  Ignored in a
// playback view and for an event with no target.  When it retargets away from a current target the
// old target and orbit are saved (the azimuth made absolute by that target's heading) so the unmount
// or the new target's deletion can restore them; the new orbit's azimuth is made absolute by the new
// target's heading; then focusCamera("orbitCamera").  The PlayerPacketStreamClient lookup is used with no null
// test.
//@WRITTEN 0x00407480 SimCameraOrbit::onOrbitEvent
bool SimCameraOrbit::onOrbitEvent( const SimEvent *event )
{
   if( ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssIsPlaybackView() )
      return true;
   const SimCameraOrbitEvent *orbitEvent = (const SimCameraOrbitEvent *) event;
   if( orbitEvent->target )
   {
      SimMovement *m = dynamic_cast<SimMovement *>( orbitEvent->target );
      float heading = 0.0f;
      if( m )
         heading = computeHeadingFromVector( &m->transform );

      if( target == 0 )
         cycleTarget( 1 );

      bool saved = false;
      if( target && !lockPending && target != orbitEvent->target )
      {
         saved = true;
         lockPending = 1;
         lockTarget = target;
         lockOrbit = orbit;
         SimMovement *t = dynamic_cast<SimMovement *>( target );
         if( t )
            lockOrbit.y += computeHeadingFromVector( &t->transform );
      }
      setOrbit( orbitEvent->target, orbitEvent->distance, orbitEvent->azimuth + heading, orbitEvent->incidence );
      if( saved )
         deleteNotify( lockTarget );
      Console->evaluate( "focusCamera(\"orbitCamera\");", true, 0, 0 );
   }
   return true;
}



IMPLEMENT_PERSISTENT_TAG( SimCameraOrbitEvent, SimCameraOrbitEventType );

//=============================================================================================
// SimCameraOrbitEvent
//=============================================================================================

// The base fields come from SimEvent's constructor chain; then the type, the target, and one 0.0f
// stored to the three floats by a chained assignment.
//@WRITTEN 0x0040761c SimCameraOrbitEvent::SimCameraOrbitEvent
SimCameraOrbitEvent::SimCameraOrbitEvent()
{
   type = SimCameraOrbitEventType;
   target = 0;
   distance = azimuth = incidence = 0.0f;
}

// A ghost flag and 10-bit index of the target (getGhostIndex is asked even for a null target: no
// test), then the three floats as raw 4-byte writes.
//@WRITTEN 0x00407668 SimCameraOrbitEvent::pack
void SimCameraOrbitEvent::pack( SimManager *, Net::PacketStream *ps, BitStream *bstream )
{
   int index = ps->getGhostManager()->getGhostIndex( target );
   if( bstream->writeFlag( index != -1 ) )
      bstream->writeInt( index, 10 );
   bstream->write( distance );
   bstream->write( azimuth );
   bstream->write( incidence );
}

// The mirror, field for field, then the address is
// SET to the receiver's "orbitCamera" by pointer: {obj, -1, 0}.
//@WRITTEN 0x004076f8 SimCameraOrbitEvent::unpack
void SimCameraOrbitEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends SimCameraOrbitEvent (PlayerManager::broadcastCameraOrbitEvent, to each ghost manager's stream);
   // no stock client posts one to a server.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 1129
   if( bstream->readFlag() )
      target = ps->getGhostManager()->resolveGhost( bstream->readInt( 10 ) );
   bstream->read( &distance );
   bstream->read( &azimuth );
   bstream->read( &incidence );
   SimObject *camera = manager->findObject( "orbitCamera" );
   address.set( camera );
}

IMPLEMENT_PERSISTENT_TAG( SimCameraOrbitKilledByEvent, SimCameraOrbitKilledByEventType );


// Posts the killed-by event: the killer's name goes to the victim's client (the manager id passed in),
// addressed to the orbit camera. The null-new path stores through NULL.
//@WRITTEN 0x004077cc postTextEvent
void postTextEvent( SimManager *manager, Int32 typeTag, const char *displayName )
{
   if( strlen( displayName ) == 0 )
      return;

   SimCameraOrbitKilledByEvent *ev = new SimCameraOrbitKilledByEvent;

   ev->address.set( 0x278, typeTag );
   strncpy( ev->name, displayName, sizeof( ev->name ) - 1 );
   ev->name[ sizeof( ev->name ) - 1 ] = 0;
   manager->postCurrentEvent( ev );
}

// The constructor is the orbit unit's out-of-line one, called by its one poster postTextEvent: the
// SimEvent base chain inlined, then this class's vtable, the type, and the name's first byte cleared.
//@WRITTEN 0x00407838 SimCameraOrbitKilledByEvent::SimCameraOrbitKilledByEvent
SimCameraOrbitKilledByEvent::SimCameraOrbitKilledByEvent()
{
   type = SimCameraOrbitKilledByEventType;
   name[ 0 ] = 0;
}

// Seven bits of strlen, then the raw bytes through the stream's own write slot (strlen is called a
// second time, as in the original).  The reader takes the same seven bits, fills the name through the read
// slot, terminates it at buf[length] (nothing clamps the length) and re-stamps the address as the
// orbit camera's receiver { 0, 0x278, 0 }.
//@WRITTEN 0x00407870 SimCameraOrbitKilledByEvent::pack
void SimCameraOrbitKilledByEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->writeInt( strlen( name ), 7 );
   bstream->write( strlen( name ), name );
}

//@WRITTEN 0x004078ac SimCameraOrbitKilledByEvent::unpack
void SimCameraOrbitKilledByEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only a server sends SimCameraOrbitKilledByEvent (postTextEvent, from the server's vehicle death);
   // no stock client posts one to a server.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 1180
   int length = bstream->readInt( 7 );
   bstream->read( length, name );
   name[ length ] = 0;
   address.set( 0x278 );
}


