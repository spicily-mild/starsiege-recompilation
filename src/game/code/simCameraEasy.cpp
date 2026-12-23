//
// simCameraEasy.cpp -- SimCameraEasy, the scripted "easy" camera, and its network event
// three class floats and the normalise counter, then the event's
// TaggedClass, then the string pool.
//

#include <ssControlAxisQueries.h>
#include <ssAngles.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>
#include <console.h>
#include <simTerrain.h>
#include <simResource.h>
#include <simCamera.h>
#include <simMovement.h>
#include <simGuiTSCtrl.h>
#include <soundFX.h>
#include <netGhostManager.h>
#include <FearPlayerPSC.h>
#include <ssActionCoordinator.h>
#include <cameraEvents.h>
#include <simCameraEasy.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 25


// Original .data floats the class reads by address (written by nothing:
static float sEasyCameraSpeedDefault = 100.0f;
static float sEasyCameraTurnRate     = 1.5f;
static float sEasyCameraTurboScale   = 5.0f;

// The keyframe counter of onCameraQuery's re-orthonormalisation.
static Int32 sEasyCameraNormaliseCount = 0;



extern float gSSCameraFarPlaneOverride;


#define SS_EASY_HUD_CONTROL_ID   0x28b



#define ssEasyNormalizeOr( vec, dx, dy, dz )                                   \
   do {                                                                        \
      if( (vec).x != 0.0f || (vec).y != 0.0f || (vec).z != 0.0f )              \
         (vec).normalize();                                                    \
      else                                                                     \
         (vec).set( (dx), (dy), (dz) );                                        \
   } while( 0 )

// One row of the 3x3 part of a transform: the original bodies store each row through a copy of the
// transform pointer.
static inline void setRow( TMat3F *t, Int32 row, const Point3F &v )
{
   t->m[ row ][ 0 ] = v.x;
   t->m[ row ][ 1 ] = v.y;
   t->m[ row ][ 2 ] = v.z;
}

#define ssEasySetRows( t, fwdv, right, up )                                    \
   do {                                                                        \
      if( (fwdv).x != 0.0f || (fwdv).y != 0.0f )                               \
      {                                                                        \
         right.set( (fwdv).y, -(fwdv).x, 0.0f );                               \
         right.normalize();                                                    \
      }                                                                        \
      else                                                                     \
         right.set( 1.0f, 0.0f, 0.0f );                                        \
                                                                               \
      m_cross( right, (fwdv), &up );                                           \
      ssEasyNormalizeOr( up, 0.0f, 0.0f, 1.0f );                               \
                                                                               \
      setRow( (t), 0, right );                                           \
      setRow( (t), 1, (fwdv) );                                          \
      setRow( (t), 2, up );                                              \
   } while( 0 )

static inline float axisScaled( TimedTransition *axis )
{
   return ssAxisSample( axis ) * axis->sampleScale;
}

//---------------------------------------------------------------------------------------------
// (nothing refers to it).  The heading of a transform: its x axis (1,0,0) taken through the rotation, then the angle
// of the result in the plane; 0 when either component is zero.
//@WRITTEN 0x00408c9c transformHeading
static float transformHeading( const TMat3F *transform )
{
   Point3F forward( 1.0f, 0.0f, 0.0f );
   Point3F out;
   RMat3F rotation = *transform;
   m_mul( forward, rotation, &out );
   if( out.x != 0.0f && out.y != 0.0f )
      return m_atan( out.x, out.y );
   return 0.0f;
}

// The camera clocks itself from its own frame timer, except when it is replaying a demo without
// the free camera.
//@WRITTEN 0x00408d3c SimCameraEasy::clockedByTimer
bool SimCameraEasy::clockedByTimer()
{
   return playbackView == 0 || gSSFreeCameraFlag != 0;
}

// Construction order: SimObject, the frame timer, the six axes, the action-map Resource; then the
// body.  Axis 0 is configured and copied into axes 1..5 by TimedTransition's implicit assignment
// (the scalars, the timer, then the three mode records), the copies' `mode` word included, so every
// copy points into axis 0's records.
//@WRITTEN 0x00408d5c SimCameraEasy::SimCameraEasy
SimCameraEasy::SimCameraEasy()
{
   mode         = EasyCameraFree;
   active       = 0;
   turbo        = 0;
   speed        = sEasyCameraSpeedDefault;
   turnRate     = sEasyCameraTurnRate;
   transform.identity();

   axis0.initModeFlags( false, 1.0f, 1.0f );
   axis0.setMode2Vector( true, 0.0f, 0.0f, 0.0f );
   axis0.setMode1Vector( true, 0.0f, 0.0f, 0.0f );
   axis0.setMode0Vector( true, 0.0f, 0.0f, 20.0f );

   axis1 = axis0;
   axis2 = axis0;
   axis3 = axis0;
   axis4 = axis0;
   axis5 = axis0;

   recordCount  = 0;
   psc          = 0;
   playbackView = 0;
   memset( &binding, 0, sizeof( binding ) );
}

//---------------------------------------------------------------------------------------------
// Only the Resource member has a destructor; then ~SimObject.
//@WRITTEN 0x0040945c SimCameraEasy::~SimCameraEasy
SimCameraEasy::~SimCameraEasy()
{
}

// Single player or demo playback only: loads "camera.sae" once and pushes it on the action handler
// with this object.  The load goes through the ResourceManager; the old Resource is unlocked by
// the assignment.
//@WRITTEN 0x004094a8 SimCameraEasy::loadActionMap
void SimCameraEasy::loadActionMap()
{
   if( gCampaignRoster.saveGameLoaded == 0 && playbackView == 0 )
      return;
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "camera.sae", true );
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->push( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// Pop this object's action map if one is loaded.
//@WRITTEN 0x0040957c SimCameraEasy::popActionMap
void SimCameraEasy::popActionMap()
{
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->pop( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// Unknown events answer false; the parent is not asked.
//@WRITTEN 0x004095d0 SimCameraEasy::processEvent
bool SimCameraEasy::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimCameraEasyEventType:
         return onEasyEvent( event );

      case SimActionEventType:
      {
         const SimActionEvent *ev = (const SimActionEvent *) event;
         switch( ev->action )
         {
            case IDACTION_MOVE_Y:
            case IDACTION_SPEED:
               axis1.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_MOVE_X:
               axis0.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_MOVE_Z:
               axis2.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_PITCH:
               axis3.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_YAW:
               axis5.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_ROLL:
               axis4.applyClampedAxisValue( ev->device, ev->fValue );
               break;
            case IDACTION_STOP:
               break;
            case IDACTION_TURBO:
               turbo = !turbo;
               break;
            default:
               return false;
         }
         return true;
      }

      case SimObjectTransformEventType:
         {
            const SimObjectTransformEvent *moved = (const SimObjectTransformEvent *) event;
            transform = moved->tmat;
         }
         return true;

      case SimGainFocusEventType:
      {
         recordCount = 0;
         active      = 1;
         SimGui::TSControl *tsc =
            dynamic_cast<SimGui::TSControl *>( manager->findObject( SS_EASY_HUD_CONTROL_ID ) );
         if( tsc )
         {
            tsc->setObject( this, 0 );
            CMDConsole::getLocked()->setVariable( "Camera", getName() );
         }
         break;
      }

      case SimCameraMountEventType:
         recordCount = 0;
         active      = 1;
         if( mode == EasyCameraFree )
            loadActionMap();
         mountFrom( ( (const SimCameraMountEvent *) event )->prevCamera );
         CMDConsole::getLocked()->setVariable( "Camera", getName() );
         break;

      case SimLoseFocusEventType:
      case SimCameraUnmountEventType:                                  //             0x415
         mode = EasyCameraFree;
         memset( &binding, 0, sizeof( binding ) );
         active = 0;
         popActionMap();
         break;

   }
   return false;
}

// Each axis is sampled once: axes 0..2 times speed into velocity, 3 and 4 raw into the angular
// rate's x and y, 5 times turnRate into its z; each sample is also times the axis's own scale.
//@WRITTEN 0x004097e0 SimCameraEasy::sampleAxes
void SimCameraEasy::sampleAxes()
{
   velocity.x    = axisScaled( &axis0 ) * speed;
   velocity.y    = axisScaled( &axis1 ) * speed;
   velocity.z    = axisScaled( &axis2 ) * speed;
   angularRate.x = axisScaled( &axis3 );
   angularRate.y = axisScaled( &axis4 );
   angularRate.z = axisScaled( &axis5 ) * turnRate;
}

//---------------------------------------------------------------------------------------------
// Joins the camera-mount set (0x17 = SimCameraMountSetId), starts its clock, and keeps
// the PlayerPacketStreamClient (id 0x27c = PlayerPSCId) with no notify link; a playback client's camera is a playback view.
//@WRITTEN 0x00409884 SimCameraEasy::onAdd
bool SimCameraEasy::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   addToSet( SimCameraMountSetId );
   lastTime = manager->getCurrentTime();
   frameTimer.reset();
   psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( psc )
      playbackView = psc->ssIsPlaybackView();
   return true;
}

// Takes the previous camera's transform when it answers a transform query, then restarts the clock.
//@WRITTEN 0x00409904 SimCameraEasy::mountFrom
void SimCameraEasy::mountFrom( SimObject *prevCamera )
{
   if( prevCamera )
   {
      SimObjectTransformQuery query;
      if( prevCamera->processQuery( &query ) )
         transform = query.tmat;
   }
   lastTime = manager->getCurrentTime();
   frameTimer.reset();
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00409958 SimCameraEasy::processQuery
bool SimCameraEasy::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimCameraQueryType:
         return onCameraQuery( (SimCameraQuery *) query );
      case SimObjectTransformQueryType:
         return onTransformQuery( (SimObjectTransformQuery *) query );
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// The camera query drives the camera: it reads $EasyCameraFOV, advances the camera by
// the frame time (the frame timer clamped to 0.5 s, or manager time in a playback view), keeps the
// rotation orthonormal every hundredth call, answers fov / near 0.4 / far (the override when > 0,
// else 1e7) / the transform with the rotation and translation flags, refreshes the HUD canvas and
// moves the sound listener.
//@WRITTEN 0x00409978 SimCameraEasy::onCameraQuery
bool SimCameraEasy::onCameraQuery( SimCameraQuery *query )
{
   fov = CMDConsole::getLocked()->getFloatVariable( "EasyCameraFOV", 0.6f );

   float dt;
   if( clockedByTimer() )
   {
      dt = (float) frameTimer.getElapsed();
      if( dt > 0.5f )
         dt = 0.5f;
      frameTimer.reset();
   }
   else
   {
      float now = manager->getCurrentTime();
      dt = now - lastTime;
      lastTime = now;
   }
   update( dt );

   sEasyCameraNormaliseCount = ( sEasyCameraNormaliseCount + 1 ) % 100;
   if( sEasyCameraNormaliseCount == 0 )
      transform.normalize();

   query->cameraInfo.fov       = fov;
   query->cameraInfo.nearPlane = 0.4f;
   query->cameraInfo.farPlane  = ( gSSCameraFarPlaneOverride > 0.0f )
                                 ? gSSCameraFarPlaneOverride
                                 : 1.0e7f;
   query->cameraInfo.tmat = transform;
   query->cameraInfo.tmat.flags |= TMat3F::Matrix_HasRotation | TMat3F::Matrix_HasTranslation;

   // No null test, as in the original: an easy camera exists only through the
   // coordinator's createCameras, so the coordinator exists whenever this runs.
   findHudObject( manager )->refreshCanvasGeometry( &query->cameraInfo );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
      sfx->setListenerTransform( query->cameraInfo.tmat, worldVelocity );
   return true;
}

//---------------------------------------------------------------------------------------------
// The transform with the rotation and translation flags.
//@WRITTEN 0x00409c10 SimCameraEasy::onTransformQuery
bool SimCameraEasy::onTransformQuery( SimObjectTransformQuery *query )
{
   query->tmat = transform;
   query->tmat.flags |= TMat3F::Matrix_HasRotation | TMat3F::Matrix_HasTranslation;
   return true;
}

//---------------------------------------------------------------------------------------------
// The mode table: 0 updateFree( dt ), 1 updateCombat, 2 and 3
// updateBetween, 4 updateLookAt, 5 updateFixed; anything else nothing.
//@WRITTEN 0x00409c28 SimCameraEasy::update
void SimCameraEasy::update( float dt )
{
   switch( mode )
   {
      case EasyCameraFree: updateFree( dt );     break;
      case EasyCameraCombat: updateCombat();       break;
      case EasyCameraBetween0:
      case EasyCameraBetween1: updateBetween();      break;
      case EasyCameraAtObject: updateLookAt();       break;
      case EasyCameraAtPoint: updateFixed();        break;
   }
}

//---------------------------------------------------------------------------------------------
// Free flight.  Below dt^2 = 1e-12 nothing moves.  The axes are sampled unless the
// camera is a recording or playback view with the free camera off; $EasyCameraSpeed
// is in km/h (x 1/3.6), turbo multiplies speed and turn rate by 5.  The rotation turns
// about the camera's own Y (roll) and X (pitch) and the world Z (yaw) with the position held at
// the origin, the local velocity is carried into world space for the listener and integrated, and
// the camera is kept $alt (default 1.0) above the terrain.
// The step test and the recording-view test are inline helpers: bcc materialises each as a bool
// (a flag materialised and re-tested, and the zero/one pair) where a plain `if` would branch on the flags.
static inline bool negligibleStep( float t ) { return t * t < 1.0e-12f; }
static inline bool isRecordingView( PlayerPacketStreamClient *p )
{
   return !p->ssIsServer() && p->getOwner()->getStreamMode() == Net::PacketStream::RecordMode
          && p->ssIsDemoRecordPending();
}

//@WRITTEN 0x00409c7c SimCameraEasy::updateFree
void SimCameraEasy::updateFree( float dt )
{
   if( negligibleStep( dt ) )
      return;

   bool recordingView = psc != 0 && isRecordingView( psc );
   if( !( recordingView || playbackView ) || gSSFreeCameraFlag )
      sampleAxes();

   speed = CMDConsole::getLocked()->getFloatVariable( "EasyCameraSpeed", sEasyCameraSpeedDefault );
   speed = 0.27777779f * speed;
   turnRate = sEasyCameraTurnRate;
   if( turbo )
   {
      speed    = sEasyCameraTurboScale * speed;
      turnRate = sEasyCameraTurboScale * turnRate;
   }

   Point3F position = transform.p;
   transform.p.set( 0.0f, 0.0f, 0.0f );
   transform.preRotateY( dt * angularRate.y );
   transform.preRotateX( dt * angularRate.x );
   transform.postRotateZ( dt * angularRate.z );

   m_mul( velocity, RMat3F( transform ), &worldVelocity );

   Point3F step = velocity;
   step *= dt;
   Point3F delta;
   m_mul( step, RMat3F( transform ), &delta );
   transform.p = position;
   transform.p += delta;

   float groundZ = 0.0f;
   bool  found   = false;
   SimTerrain *terrain =
      dynamic_cast<SimTerrain *>( manager->findObject( SimTerrainId ) );
   if( terrain )
   {
      CollisionSurface info;
      if( terrain->getSurfaceInfo( Point2F( transform.p.x, transform.p.y ), &info ) )
      {
         groundZ = info.position.z;
         found   = true;
      }
   }
   float alt = CMDConsole::getLocked()->getFloatVariable( "alt", 1.0f );
   if( transform.p.z - groundZ < alt && found )
      transform.p.z = alt + groundZ;
}

//---------------------------------------------------------------------------------------------
// The tag-6 demo writer.  A bound camera
// writes one 0 byte.  A free camera writes 1, 1, re-samples its axes, then a keyframe flag -- set
// on every thirtieth record, followed by the 0x34-byte transform -- then velocity and angularRate.
//@WRITTEN 0x0040a15c SimCameraEasy::writeDemoState
void SimCameraEasy::writeDemoState( StreamIO *stream )
{
   if( mode == EasyCameraFree )
   {
      UInt8 present = 1;
      stream->write( 1, &present );
   }
   else
   {
      UInt8 bound = 0;
      stream->write( 1, &bound );
      return;
   }
   UInt8 freeCam = 1;
   stream->write( 1, &freeCam );
   sampleAxes();
   if( recordCount++ % 30 == 0 )
   {
      UInt8 key = 1;
      stream->write( 1, &key );
      stream->write( sizeof( transform ), &transform );
   }
   else
   {
      UInt8 key = 0;
      stream->write( 1, &key );
   }
   stream->write( sizeof( velocity ), &velocity );
   stream->write( sizeof( angularRate ), &angularRate );
}

// The binders' demo record, written only while the client is recording: 1, 0, then the mode, the
// two objects' ghost indices (0 for none), side, angle and the two offsets.
//@WRITTEN 0x0040a234 SimCameraEasy::writeDemoBinding
void SimCameraEasy::writeDemoBinding()
{
   PlayerPacketStreamClient *p = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( p->ssIsServer() )
      return;
   if( p->getOwner()->getStreamMode() != Net::PacketStream::RecordMode )
      return;
   if( !p->ssIsDemoRecordPending() )
      return;

   StreamIO *stream = p->recordPacketEvent( this );
   UInt8 present = 1;
   stream->write( 1, &present );
   UInt8 freeCam = 0;
   stream->write( 1, &freeCam );
   Int32 m = mode;
   stream->write( 4, &m );
   if( binding.object0 )
   {
      Int32 ghost = ( (SimNetObject *) binding.object0 )->getNetIndex();
      stream->write( 4, &ghost );
   }
   else
   {
      Int32 ghost = 0;
      stream->write( 4, &ghost );
   }
   if( binding.object1 )
   {
      Int32 ghost = ( (SimNetObject *) binding.object1 )->getNetIndex();
      stream->write( 4, &ghost );
   }
   else
   {
      Int32 ghost = 0;
      stream->write( 4, &ghost );
   }
   Int32 side = binding.side;
   stream->write( 4, &side );
   float angle = binding.angle;
   stream->write( 4, &angle );
   stream->write( sizeof( binding.objectOffset ), &binding.objectOffset );
   stream->write( sizeof( binding.cameraOffset ), &binding.cameraOffset );
}

//---------------------------------------------------------------------------------------------
// The tag-6 demo reader.  Three shapes on
// the first two bytes: 0 -> nothing; 1,1 -> a keyframe flag, the optional transform, velocity and
// angularRate (into a scratch block while the free camera is on); 1,0 -> a binding (ghost indices
// resolved through object 0x25, GhostManagerId), applied only while the free camera is off.
//@WRITTEN 0x0040a38c SimCameraEasy::readDemoRecord
void SimCameraEasy::readDemoRecord( StreamIO *stream )
{
   UInt8 present;
   stream->read( 1, &present );
   if( present == 0 )
      return;
   UInt8 freeCam;
   stream->read( 1, &freeCam );
   if( freeCam != 0 )
   {
      UInt8 key;
      stream->read( 1, &key );
      if( gSSFreeCameraFlag )
      {
         UInt8 scratch[ 52 ];
         if( key )
            stream->read( 0x34, scratch );
         stream->read( 0xc, scratch );
         stream->read( 0xc, scratch );
      }
      else
      {
         if( key )
            stream->read( sizeof( transform ), &transform );
         stream->read( sizeof( velocity ), &velocity );
         stream->read( sizeof( angularRate ), &angularRate );
      }
      return;
   }

   Net::GhostManager *gm = (Net::GhostManager *) manager->findObject( GhostManagerId );
   Int32 newMode;
   stream->read( 4, &newMode );
   SSCameraEasyBinding b;
   memset( &b, 0, sizeof( b ) );
   Int32 ghost0;
   Int32 ghost1;
   stream->read( 4, &ghost0 );
   if( ghost0 )
      b.object0 = gm->resolveGhost( ghost0 );
   stream->read( 4, &ghost1 );
   if( ghost1 )
      b.object1 = gm->resolveGhost( ghost1 );
   stream->read( 4, &b.side );
   stream->read( 4, &b.angle );
   stream->read( sizeof( b.objectOffset ), &b.objectOffset );
   stream->read( sizeof( b.cameraOffset ), &b.cameraOffset );
   if( gSSFreeCameraFlag == 0 )
   {
      setObjects( b.object0, b.object1 );
      binding = b;
      mode    = newMode;
   }
}

//---------------------------------------------------------------------------------------------
// Back to free flight: the binding cleared, mode 0.  The notify links are left.
//@WRITTEN 0x0040a55c SimCameraEasy::release
void SimCameraEasy::release()
{
   memset( &binding, 0, sizeof( binding ) );
   mode = EasyCameraFree;
}

//---------------------------------------------------------------------------------------------
// Losing either bound object releases the camera and refocuses the player.  The
// parent's onDeleteNotify is not called.
//@WRITTEN 0x0040a57c SimCameraEasy::onDeleteNotify
void SimCameraEasy::onDeleteNotify( SimObject *object )
{
   if( object == binding.object1 || object == binding.object0 )
   {
      release();
      Console->evaluate( "focusCamera(\"player\");", true, 0, 0 );
   }
}

//---------------------------------------------------------------------------------------------
// Modes 4 and 5: the camera sits at cameraOffset and looks at object0's point
// objectOffset (in object0's frame).
//@WRITTEN 0x0040a5a8 SimCameraEasy::updateLookAt
void SimCameraEasy::updateLookAt()
{
   SimObjectTransformQuery query;
   binding.object0->processQuery( &query );
   Point3F target;
   Point3F right;
   Point3F fwd;
   Point3F up;
   m_mul( binding.objectOffset, query.tmat, &target );
   fwd = target;
   fwd -= binding.cameraOffset;
   ssEasyNormalizeOr( fwd, 0.0f, 1.0f, 0.0f );
   ssEasySetRows( &transform, fwd, right, up );
   transform.p = binding.cameraOffset;
   keepAboveTerrain();
}

//---------------------------------------------------------------------------------------------
// Mode 5's entry: the same update, through its own call.
//@WRITTEN 0x0040a8c4 SimCameraEasy::updateFixed
void SimCameraEasy::updateFixed()
{
   updateLookAt();
}

//---------------------------------------------------------------------------------------------
// Modes 2 and 3: the eye is one object's position raised by objectOffset.z, looking
// at the other's, then moved objectOffset.y along the view (negative: behind).  Mode 2 puts the eye
// on object0, mode 3 on object1.  Neither query's answer is tested.
//@WRITTEN 0x0040a8cc SimCameraEasy::updateBetween
void SimCameraEasy::updateBetween()
{
   SimObjectTransformQuery eyeQuery;
   SimObjectTransformQuery targetQuery;
   if( mode == EasyCameraBetween0 )
   {
      binding.object0->processQuery( &eyeQuery );
      binding.object1->processQuery( &targetQuery );
   }
   else
   {
      binding.object0->processQuery( &targetQuery );
      binding.object1->processQuery( &eyeQuery );
   }
   Point3F eye = eyeQuery.tmat.p;
   eye.z += binding.objectOffset.z;
   Point3F right;
   Point3F fwd;
   Point3F up;
   fwd = targetQuery.tmat.p - eye;
   ssEasyNormalizeOr( fwd, 0.0f, 1.0f, 0.0f );
   Point3F back = fwd;
   back *= binding.objectOffset.y;
   eye += back;
   ssEasySetRows( &transform, fwd, right, up );
   transform.p = eye;
   keepAboveTerrain();
}

//---------------------------------------------------------------------------------------------
// Mode 1, the combat camera: a point on the circle through object0 and object1 whose
// chord subtends `angle` at it, on the side `side` chooses, 10 units up and kept 2 above the
// terrain, looking at the midpoint of the two.  k = 2 - 2 cos(angle), r = +-sqrt( 4 k d^2 ) / 2k
// (the quadratic k r^2 - d^2 = 0 with b = 0), the bearing from the law of cosines.  A negative
// discriminant or coincident objects leave the camera where it is.
//
// The original body keeps two dead locals;
// they are written below so the frame and the stores are the original's.
//@WRITTEN 0x0040ad70 SimCameraEasy::updateCombat
void SimCameraEasy::updateCombat()
{
   float r0, r1;
   Point3F a, b, pos;
   SimObjectTransformQuery query;
   binding.object0->processQuery( &query );
   a = query.tmat.p;
   binding.object1->processQuery( &query );
   b = query.tmat.p;

   float dist = m_dist( a, b );
   float k  = 2.0f - m_cos( binding.angle ) * 2.0f;
   float qb = 0.0f;
   float qc = -( dist * dist );
   float disc = qb * qb - 4.0f * k * qc;
   if( disc < 0.0f )
      return;
   if( binding.side == 0 )
      r0 = r1 = ( m_sqrt( disc ) + -qb ) / ( 2.0f * k );
   else
      r0 = r1 = ( -qb - m_sqrt( disc ) ) / ( 2.0f * k );

   float cosB = ( r0 * r0 + dist * dist - r1 * r1 ) / ( 2.0f * r0 * dist );
   float sinB = m_sin( m_acosSafe( cosB ) );   // stable build: domain guard, no Borland math-error box (m_domain.h)

   Point3F dir = b - a;
   if( dir.x == 0.0f && dir.y == 0.0f && dir.z == 0.0f )
      return;
   dir.normalize();

   pos.x = dir.x * cosB - dir.y * sinB;
   pos.y = dir.x * sinB + dir.y * cosB;
   Point3F flat;                                                       // written and never read, as in the original:
   flat.z = 0.0f;
   Point3F away = -pos;
   pos *= r0;
   pos.z = 10.0f;
   pos += a;

   float h;
   if( getTerrainHeight( pos, &h ) && h + 2.0f >= pos.z )
      pos.z = h + 2.0f;

   Point3F right, look, up;
   look = ( a + b ) * 0.5f;
   look -= pos;
   ssEasyNormalizeOr( look, 0.0f, 1.0f, 0.0f );
   ssEasySetRows( &transform, look, right, up );
   transform.p = pos;
}

//---------------------------------------------------------------------------------------------
// At least 2 above the terrain under the camera.
//@WRITTEN 0x0040b61c SimCameraEasy::keepAboveTerrain
void SimCameraEasy::keepAboveTerrain()
{
   float h;
   if( getTerrainHeight( transform.p, &h )
       && h + 2.0f >= transform.p.z )
      transform.p.z = h + 2.0f;
}

//---------------------------------------------------------------------------------------------
// Swap the two bound objects, moving the notify links with them.
//@WRITTEN 0x0040b65c SimCameraEasy::setObjects
void SimCameraEasy::setObjects( SimObject *object0, SimObject *object1 )
{
   // stable build: both slots share ONE delete-notify link per object
   // (SimObjectList::pushBack dedups). 1.004 cleared the old object1 after linking the new object0, so
   // setObjects( B, x ) from ( A, B ) left object0 = B with no link (and the same for an object in both slots):
   // its deletion was never seen and the camera kept the freed pointer. An old object is now let go only when
   // neither new slot holds it; the slots and the links that remain are as in 1.004.
   SimObject *old0 = binding.object0;
   SimObject *old1 = binding.object1;
#line 765
   binding.object0 = object0;
   binding.object1 = object1;
   if( old0 && old0 != object0 && old0 != object1 )
      clearNotify( old0 );
   if( old1 && old1 != old0 && old1 != object0 && old1 != object1 )
      clearNotify( old1 );
#line 766
   if( binding.object0 )
      deleteNotify( binding.object0 );
#line 771
   if( binding.object1 )
      deleteNotify( binding.object1 );
}

//---------------------------------------------------------------------------------------------
// Mode 1.  The action map is popped first, unconditionally; the binding needs an
// angle over one degree and both objects.
//@WRITTEN 0x0040b6bc SimCameraEasy::bindCombat
void SimCameraEasy::bindCombat( SimObject *object0, SimObject *object1, float angle, Int32 side )
{
   popActionMap();
   if( angle > SS_DEGREES( 1.0 ) && object0 && object1 )
   {
      mode = EasyCameraCombat;
      setObjects( object0, object1 );
      binding.angle = angle;
      binding.side  = side;
      writeDemoBinding();
   }
}

//---------------------------------------------------------------------------------------------
// Mode 2 (eye on object0).
//@WRITTEN 0x0040b71c SimCameraEasy::bindBetween
void SimCameraEasy::bindBetween( SimObject *object0, SimObject *object1, const Point3F &offset )
{
   popActionMap();
   if( object0 && object1 )
   {
      mode = EasyCameraBetween0;
      setObjects( object0, object1 );
      binding.objectOffset = offset;
      writeDemoBinding();
   }
}

//@WRITTEN 0x0040b774 SimCameraEasy::bindBetweenReversed
void SimCameraEasy::bindBetweenReversed( SimObject *object0, SimObject *object1, const Point3F &offset )
{
   popActionMap();
   if( object0 && object1 )
   {
      mode = EasyCameraBetween1;
      setObjects( object0, object1 );
      binding.objectOffset = offset;
      writeDemoBinding();
   }
}

// Mode 4: the camera at cameraOffset in the object's frame, raised to the terrain plus
// cameraOffset.z when it would be at or under it; looking at objectOffset.  With no object nothing
// changes (and the action map stays).
//@WRITTEN 0x0040b7cc SimCameraEasy::bindAtObject
void SimCameraEasy::bindAtObject( SimObject *object, const Point3F &objectOffset, const Point3F &cameraOffset )
{
   if( object == 0 )
      return;
   popActionMap();
   mode = EasyCameraAtObject;
   setObjects( object, 0 );
   binding.objectOffset = objectOffset;
   m_mul( cameraOffset,
          static_cast<SimMovement *>( object )->getTransform(),
          &binding.cameraOffset );
   float h;
   if( getTerrainHeight( binding.cameraOffset, &h )
       && binding.cameraOffset.z <= h )
      binding.cameraOffset.z = h + cameraOffset.z;
   writeDemoBinding();
}

//---------------------------------------------------------------------------------------------
// Mode 5: the camera at a fixed world position, raised to the terrain plus 2 when it
// would be at or under it; looking at the object's objectOffset.  No object, no change.
//@WRITTEN 0x0040b874 SimCameraEasy::bindAtPoint
void SimCameraEasy::bindAtPoint( SimObject *object, const Point3F &objectOffset, const Point3F &position )
{
   if( object == 0 )
      return;
   popActionMap();
   mode = EasyCameraAtPoint;
   setObjects( object, 0 );
   binding.objectOffset = objectOffset;
   binding.cameraOffset = position;
   float h;
   if( getTerrainHeight( binding.cameraOffset, &h )
       && binding.cameraOffset.z <= h )
      binding.cameraOffset.z = h + 2.0f;
   writeDemoBinding();
}

//---------------------------------------------------------------------------------------------
// The terrain's surface height under a point: object 8 (SimTerrainId) with NO cast,
// getSurfaceInfo at (x, y), the surface's position.z.
//@WRITTEN 0x0040b920 SimCameraEasy::getTerrainHeight
bool SimCameraEasy::getTerrainHeight( const Point3F &pos, float *height )
{
   SimTerrain *terrain = (SimTerrain *) manager->findObject( SimTerrainId );
   if( terrain )
   {
      CollisionSurface info;
      if( terrain->getSurfaceInfo( Point2F( pos.x, pos.y ), &info ) )
      {
         *height = info.position.z;
         return true;
      }
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// SimCameraEasyEvent (0x447), delivered by its unpack to this object.  Ignored in a
// playback view (the recording carries the camera); otherwise both objects cast to SimMovement,
// then mode 1 combat, 2 between, 4 at-object, 5 at-point -- each followed by
// focusCamera("easyCamera") -- or 6 focusCamera("player").  0, 3 and anything else do nothing.
// The PlayerPacketStreamClient lookup is used with no null test.
//@WRITTEN 0x0040b980 SimCameraEasy::onEasyEvent
bool SimCameraEasy::onEasyEvent( const SimEvent *event )
{
   if( ( (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId ) )->ssIsPlaybackView() )
      return true;

   const SimCameraEasyEvent *ev = (const SimCameraEasyEvent *) event;

   SimObject *object0 = dynamic_cast<SimMovement *>( ev->object0 );
   SimObject *object1 = dynamic_cast<SimMovement *>( ev->object1 );
   switch( ev->mode )
   {
      case EasyCameraCombat:
         bindCombat( object0, object1, ev->angle, ev->side );
         Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         break;
      case EasyCameraBetween0:
         bindBetween( object0, object1, ev->objectOffset );
         Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         break;
      case EasyCameraAtObject:
         bindAtObject( object0, ev->objectOffset, ev->cameraOffset );
         Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         break;
      case EasyCameraAtPoint:
         bindAtPoint( object0, ev->objectOffset, ev->cameraOffset );
         Console->evaluate( "focusCamera(\"easyCamera\");", true, 0, 0 );
         break;
      case EasyCameraPlayer:
         Console->evaluate( "focusCamera(\"player\");", true, 0, 0 );
         break;
   }
   return true;
}


IMPLEMENT_PERSISTENT_TAG( SimCameraEasyEvent, SimCameraEasyEventType );

//=============================================================================================
// SimCameraEasyEvent
//=============================================================================================

//@WRITTEN 0x0040bb04 SimCameraEasyEvent::SimCameraEasyEvent
SimCameraEasyEvent::SimCameraEasyEvent()
{
   type    = SimCameraEasyEventType;
   mode    = EasyCameraFree;
   side    = 0;
   object0 = 0;
   object1 = 0;
   angle   = 0;
   objectOffset.set( 0, 0, 0 );
   cameraOffset.set( 0, 0, 0 );
}

// pointer is non-null.
//@WRITTEN 0x0040bb78 SimCameraEasyEvent::pack
void SimCameraEasyEvent::pack( SimManager *, Net::PacketStream *ps, BitStream *bstream )
{
   Net::GhostManager *gm = ps->getGhostManager();
   bstream->writeInt( mode, 4 );

   int index = -1;
   if( object0 )
      index = gm->getGhostIndex( object0 );
   if( bstream->writeFlag( index != -1 ) )
      bstream->writeInt( index, 10 );

   index = -1;
   if( object1 )
      index = gm->getGhostIndex( object1 );
   if( bstream->writeFlag( index != -1 ) )
      bstream->writeInt( index, 10 );

   bstream->writeInt( side, 4 );
   bstream->write( angle );
   bstream->write( sizeof( objectOffset ), &objectOffset );
   bstream->write( sizeof( cameraOffset ), &cameraOffset );
}

// The mirror, and the address SET to the receiver's "easyCamera".
//@WRITTEN 0x0040bc60 SimCameraEasyEvent::unpack
void SimCameraEasyEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends SimCameraEasyEvent (PlayerManager::broadcastCameraEasyEvent, to each ghost manager's stream);
   // no stock client posts one to a server.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 971
   Net::GhostManager *gm = ps->getGhostManager();
   mode = bstream->readInt( 4 );
   if( bstream->readFlag() )
      object0 = gm->resolveGhost( bstream->readInt( 10 ) );
   if( bstream->readFlag() )
      object1 = gm->resolveGhost( bstream->readInt( 10 ) );
   side = bstream->readInt( 4 );
   bstream->read( &angle );
   bstream->read( sizeof( objectOffset ), &objectOffset );
   bstream->read( sizeof( cameraOffset ), &cameraOffset );
   SimObject *camera = manager->findObject( "easyCamera" );
   address.set( camera );
}
