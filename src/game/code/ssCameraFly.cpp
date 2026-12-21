
#include <grdFile.h>              // .dtb/.dtf default-argument literals open the string pool
#include <ssAngles.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>
#include <simAction.h>
#include <simResource.h>
#include <simCamera.h>
#include <console.h>
#include <soundFX.h>
#include <FearPlayerPSC.h>
#include <ssActionCoordinator.h>
#include <simCameraFly.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 17

static void projectComposed( SSFlyLinearState *s, const Point3F &input, const QuatF &orientation, float dt );

extern bool gSSFreeCameraFlag;
// Defined in ssOnAddInit.cpp (the axis servo) and esBasePlugin.cpp.
extern float gSSCameraFarPlaneOverride;


// The two speed tunables (never written) and the camera's own constants.
static float sFlySpeed      = 100.0f;
static float sFlyTurboSpeed = 1000.0f;
#define SS_FLY_RADIUS           1.75f
#define SS_FLY_FOV              0.6f
#define SS_FLY_NEAR             0.4f

//---------------------------------------------------------------------------------------------
// The scaled axis sample, inlined six times by sampleAxes: the axis pointer lives in one register
// across the call and the multiply by its scale.
static inline float scaledSample( TimedTransition *axis )
{
   return ssAxisSample( axis ) * axis->sampleScale;
}

// The orientation taken from a rotation: the transform-event arm reaches QuatF::set( RMat3F ) with the
// matrix and the quaternion swapped, the shape of an inline helper whose parameters are
// ( matrix, quaternion ).
static inline void setOrientation( const RMat3F &m, QuatF &q )
{
   q.set( m );
}

static inline void copyPoint( Point3F &dst, const Point3F &src )
{
   dst = src;
}

// "Is this client replaying a demo": not the server's PSC and its stream in playback mode
static inline bool isPlayback( PlayerPacketStreamClient *p )
{
   return !p->ssIsServer() && p->getOwner()->getStreamMode() == Net::PacketStream::PlaybackMode;
}

// Is this client recording a demo: not the server's PSC, its stream in record mode, and the
// demo-record flag set (the playback twin is loadCameraResource's test).
static inline bool isRecording( PlayerPacketStreamClient *p )
{
   return !p->ssIsServer() && p->getOwner()->getStreamMode() == Net::PacketStream::RecordMode
          && p->ssIsDemoRecordPending();
}

// SimCollideable, the two input vectors, the two integrator states, the action-map Resource, the
// sphere image and the six axes; then the body.  The base's Ghostable bit is cleared.  Axis 0 is
// configured and copied into the other five by the implicit assignment, the copies' `mode` word
// included.  The camera starts 500 up.
//@WRITTEN 0x00490678 SimCameraFly::SimCameraFly
SimCameraFly::SimCameraFly()
{
   netFlags.clear( Ghostable );
   psc = 0;
   mounted = 0;
   turbo = 0;
   linearInput.set( 0.0f, 0.0f, 0.0f );
   angularInput.set( 0.0f, 0.0f, 0.0f );
   linear.setSpeeds( sFlySpeed, sFlySpeed * 0.5f, sFlySpeed * 0.3 );
   angular.setRates( SS_DEGREES( 90.0 ), SS_DEGREES( 45.0 ), 0.69813174f );   // 40 degrees, as the original rounds it
   linear.position.set( 0.0f, 0.0f, 500.0f );

   axis0.initModeFlags( false, 1.0f, 1.0f );
   axis0.setMode2Vector( true, 0.0f, 0.0f, 0.0f );
   axis0.setMode1Vector( true, 0.0f, 0.0f, 0.0f );
   axis0.setMode0Vector( true, 0.0f, 0.0f, 20.0f );

   axis1 = axis0;
   axis2 = axis0;
   axis3 = axis0;
   axis4 = axis0;
   axis5 = axis0;

   collisionMask = 0x3202;
   type = 0;
   collisionImage.radius = SS_FLY_RADIUS;
   collisionImage.center.set( 0.0f, 0.0f, 0.0f );
   boundingBox.fMin.set( -SS_FLY_RADIUS, -SS_FLY_RADIUS, -SS_FLY_RADIUS );
   boundingBox.fMax.set( +SS_FLY_RADIUS, +SS_FLY_RADIUS, +SS_FLY_RADIUS );
}

// The sphere image's destructor, the Resource (unlock), then ~SimCollideable.
//@WRITTEN 0x00490e30 SimCameraFly::~SimCameraFly
SimCameraFly::~SimCameraFly()
{
}

//---------------------------------------------------------------------------------------------
// The transform event places the camera (position and orientation) and stops it; the
// action events go to the axis router; mount loads the action map, stops the camera and takes the
// previous camera's transform; unmount pops the map.  Unknown events answer false; the parent is
// not asked.
//@WRITTEN 0x00490e88 SimCameraFly::processEvent
bool SimCameraFly::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimActionEventType:
         return onActionEvent( (const SimActionEvent *) event );

      case SimObjectTransformEventType:
      {
         const SimObjectTransformEvent *ev = (const SimObjectTransformEvent *) event;
         setOrientation( ev->tmat, angular.orientation );
         const Point3F &p = ev->tmat.p;
         linear.position = p;
         linear.velocity.set( 0.0f, 0.0f, 0.0f );
         angular.velocity.set( 0.0f, 0.0f, 0.0f );
         break;
      }

      case SimCameraMountEventType:
         if( !mounted )
         {
            loadActionMap();
            linear.velocity.set( 0.0f, 0.0f, 0.0f );
            angular.velocity.set( 0.0f, 0.0f, 0.0f );
            snapshotTarget( ( (const SimCameraMountEvent *) event )->prevCamera );
            mounted = 1;
         }
         Console->setVariable( "Camera", getName() );
         break;

      case SimCameraUnmountEventType:
         if( mounted )
         {
            if( actionMap.operator bool() )
               SimActionHandler::find( manager )->pop( this, actionMap );
            mounted = 0;
         }
         break;

      default:
         return false;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// Joins the camera-mount set (0x17), takes an id when it has none, starts its clock,
// enters the root container, and keeps the PlayerPacketStreamClient (0x27c) with no notify link.
//@WRITTEN 0x00490fe4 SimCameraFly::onAdd
bool SimCameraFly::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   addToSet( SimCameraMountSetId );
   if( id == 0 )
      manager->assignId( this, 0 );
   lastTime = manager->getCurrentTime();
   SimContainer *root = 0;
   root = findObject( manager, SimRootContainerId, root );
   root->addObject( this );
   psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   return true;
}

//---------------------------------------------------------------------------------------------
// The camera query steps the camera and answers the listener view; the transform query
// answers the orientation and position; the image-transform query copies the transform; the
// collision-image query answers the one sphere at the transform.
//@WRITTEN 0x00491054 SimCameraFly::processQuery
bool SimCameraFly::processQuery( SimQuery *query )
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
// The camera query drives the camera: it advances by
// the frame time, then answers fov 0.6, near 0.4, far (the override when > 0, else 1e7) and the
// transform, re-orthonormalised; the coordinator's fade is applied and the sound listener follows
// with the camera's velocity.
//@WRITTEN 0x004910c0 SimCameraFly::onCameraQuery
bool SimCameraFly::onCameraQuery( SimCameraQuery *query )
{
   float now = manager->getCurrentTime();
   float dt = now - lastTime;
   lastTime = now;
   integrate( dt );
   query->cameraInfo.fov       = SS_FLY_FOV;
   query->cameraInfo.nearPlane = SS_FLY_NEAR;
   query->cameraInfo.farPlane  = ( gSSCameraFarPlaneOverride > 0.0f )
                                 ? gSSCameraFarPlaneOverride
                                 : 1.0e7f;
   query->cameraInfo.tmat = getTransform();
   query->cameraInfo.tmat.normalize();
   findHudObject( manager )->refreshCanvasGeometry( &query->cameraInfo );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
      sfx->setListenerTransform( query->cameraInfo.tmat, linear.velocity );
   return true;
}

//---------------------------------------------------------------------------------------------
// Position from the linear state, rotation from the orientation; the translation flag
// is raised (the rotation flag is makeMatrix's).
//@WRITTEN 0x004912e4 SimCameraFly::onTransformQuery
bool SimCameraFly::onTransformQuery( SimObjectTransformQuery *query )
{
   TMat3F &m = query->tmat;
   QuatF &q = angular.orientation;
   const Point3F &pos = linear.position;
   m.p = pos;
   q.makeMatrix( &m );
   m.flags |= TMat3F::Matrix_HasTranslation;
   return true;
}

// Each of the six axes is sampled once, times its own scale: the three translation inputs, then
// the three rotation inputs.
//@WRITTEN 0x00491314 SimCameraFly::sampleAxes
void SimCameraFly::sampleAxes()
{
   linearInput.x  = scaledSample( &axis0 );
   linearInput.y  = scaledSample( &axis1 );
   linearInput.z  = scaledSample( &axis2 );
   angularInput.x = scaledSample( &axis3 );
   angularInput.y = scaledSample( &axis4 );
   angularInput.z = scaledSample( &axis5 );
}

//---------------------------------------------------------------------------------------------
// One frame.  Under dt^2 < 1e-12 nothing moves.  The axes are sampled unless a recording
// client is replaying them (the free camera flag overrides).  The two integrator states are saved,
// the orientation and then the position integrated, and the sphere moved to the new place up to
// three times: a clear move is committed and ends the frame; a blocked one sums the surface normals
// the camera is moving into, and when that normal opposes the velocity both states are restored, the
// velocity gains 1.5 times its normal component back along the normal (a bounce), and the position is
// integrated again with no input.  After three failures both states are restored.
// The bounced velocity goes through a named copy before it is stored (`bounced`): `Point3F( velocity )`
// in the assignment builds the same slot but loads `this` before it, and a by-value inline setter does not match.
//@WRITTEN 0x004913a0 SimCameraFly::integrate
void SimCameraFly::integrate( float dt )
{
   if( IsZero( dt ) )
      return;

   bool recording = psc != 0 && isRecording( psc );
   if( !recording || gSSFreeCameraFlag )
      sampleAxes();

   SSFlyLinearState  savedLinear  = linear;
   SSFlyAngularState savedAngular = angular;
   angular.integrateOrientation( angularInput, dt );
   projectComposed( &linear, linearInput, angular.orientation, dt );

   Int32 attempt = 0;
   for( ;; )
   {
      if( ++attempt > 3 )
      {
         linear = savedLinear;
         angular = savedAngular;
         return;
      }
      bool anyOpposing = false;
      SimCollisionInfoList hits;

      TMat3F pos( angular.orientation, linear.position );
      if( setPosition( pos, &hits, false ) )
         return;

      Point3F velocity = linear.velocity;
      Point3F pushOut( 0.0f, 0.0f, 0.0f );
      for( Int32 h = 0; h < hits.size(); h++ )
      {
         CollisionSurfaceList &surfaces = hits[ h ].surfaces;
         for( Int32 s = 0; s < surfaces.size(); s++ )
         {
            const Point3F &normal = surfaces[ s ].normal;
            Point3F world;
            m_mul( normal, RMat3F( surfaces.tWorld ), &world );
            const float opposing = m_dot( velocity, world );
            if( opposing < 0.0f )
            {
               pushOut += world;
               anyOpposing = true;
            }
         }
      }

      if( anyOpposing )
      {
         pushOut.normalize();
         float along = m_dot( velocity, pushOut );
         if( along < 0.0f )
         {
            linear = savedLinear;
            pushOut *= -1.5f * along;
            velocity += pushOut;
            Point3F bounced = velocity;
            linear.velocity = bounced;
            projectComposed( &linear, Point3F( 0.0f, 0.0f, 0.0f ), angular.orientation, dt );
         }
      }
      else
      {
         setPosition( pos, &hits, true );
         return;
      }
   }
}

//---------------------------------------------------------------------------------------------
// *v kept within `window` of `center`.
//@WRITTEN 0x0049192c clampToWindow
void clampToWindow( float *v, float center, float window )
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
// The tag-7 demo writer, called by the original
// PlayerPacketStreamClient: the axes are re-sampled, then the two inputs, the position, the linear
// velocity, the orientation and the angular velocity are written, 0xc / 0xc / 0xc / 0xc / 0x10 / 0xc
// bytes.
//@WRITTEN 0x00491970 SimCameraFly::recordCameraPathToDemo
void SimCameraFly::recordCameraPathToDemo( StreamIO *stream )
{
   sampleAxes();
   stream->write( sizeof( linearInput ), &linearInput );
   stream->write( sizeof( angularInput ), &angularInput );
   stream->write( sizeof( linear.position ), &linear.position );
   stream->write( sizeof( linear.velocity ), &linear.velocity );
   stream->write( sizeof( angular.orientation ), &angular.orientation );
   stream->write( sizeof( angular.velocity ), &angular.velocity );
}

//---------------------------------------------------------------------------------------------
// The tag-7 demo reader, the exact reader of
// recordCameraPathToDemo: the two inputs, then position, velocity, orientation and angular velocity
// into a scratch block.  Without the free camera the velocities are taken, the position is kept
// within 2.0 of the recorded one on each axis, and the orientation is replaced when it is more than
// 2 degrees from the recorded one.  (The two input reads are one arm each, identical, as in the original.)
static inline float orientationDot( const QuatF &a, const QuatF *b )
{
   float cosine = a.x * b->x + a.y * b->y + a.z * b->z + a.w * b->w;
   return cosine;
}

//@WRITTEN 0x004919f0 SimCameraFly::readDemoRecord
void SimCameraFly::readDemoRecord( StreamIO *stream )
{
   Point3F recPosition;
   Point3F recVelocity;
   QuatF   recOrientation;
   Point3F recAngular;

   if( gSSFreeCameraFlag )
   {
      stream->read( sizeof( linearInput ), &linearInput );
      stream->read( sizeof( angularInput ), &angularInput );
   }
   else
   {
      stream->read( sizeof( linearInput ), &linearInput );
      stream->read( sizeof( angularInput ), &angularInput );
   }
   stream->read( sizeof( recPosition ), &recPosition );
   stream->read( sizeof( recVelocity ), &recVelocity );
   stream->read( sizeof( recOrientation ), &recOrientation );
   stream->read( sizeof( recAngular ), &recAngular );

   if( !gSSFreeCameraFlag )
   {
      linear.velocity = recVelocity;
      angular.velocity = recAngular;
      clampToWindow( &linear.position.x, recPosition.x, 2.0f );
      clampToWindow( &linear.position.y, recPosition.y, 2.0f );
      clampToWindow( &linear.position.z, recPosition.z, 2.0f );
      if( acos( m_clampUnitF( orientationDot( recOrientation, &angular.orientation ), -1.0f ) ) > ( 2.0 * M_PI / 180.0 ) )   // stable build: dot clamped to [-1, 1], a NaN resets to the record
         angular.orientation = recOrientation;
   }
}

//---------------------------------------------------------------------------------------------
// Take the previous camera's position and orientation when it answers a transform
// query, and restart the clock.
//@WRITTEN 0x00491b78 SimCameraFly::snapshotTarget
void SimCameraFly::snapshotTarget( SimObject *target )
{
   if( target )
   {
      SimObjectTransformQuery query;
      if( target->processQuery( &query ) )
      {
         linear.position = query.tmat.p;
         angular.orientation.set( query.tmat );
      }
   }
   lastTime = manager->getCurrentTime();
}

//---------------------------------------------------------------------------------------------
// The nine-entry action table: six axes, stop
// (velocities and orientation reset), and the turbo toggle, which retunes the linear speeds to the
// turbo or the normal tunable.  Anything else answers false.
//@WRITTEN 0x00491bdc SimCameraFly::onActionEvent
bool SimCameraFly::onActionEvent( const SimActionEvent *ev )
{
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
         linear.velocity.set( 0.0f, 0.0f, 0.0f );
         angular.velocity.set( 0.0f, 0.0f, 0.0f );
         angular.orientation.set( EulerF( 0.0f, 0.0f, 0.0f ) );
         break;
      case IDACTION_TURBO:
         turbo = !turbo;
         if( turbo )
            linear.setSpeeds( sFlyTurboSpeed, sFlyTurboSpeed * 0.5f, sFlyTurboSpeed * 0.3 );
         else
            linear.setSpeeds( sFlySpeed, sFlySpeed * 0.5f, sFlySpeed * 0.3 );
         break;
      default:
         return false;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// Not for a recording client's view, and in a client
// replaying a demo only with a save game loaded: load "camera.sae" once (the old Resource is
// unlocked by the assignment) and push it on the action handler with this object.
//@WRITTEN 0x00491d8c SimCameraFly::loadActionMap
void SimCameraFly::loadActionMap()
{
   if( gCampaignRoster.saveGameLoaded == 0 )
   {
      if( psc == 0 )
         return;
      if( isPlayback( psc ) )
         return;
   }
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "camera.sae", true );
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->push( this, actionMap );
}

// The linear state's constructor: all eleven dwords cleared.  Its two arguments (the input
// vectors) are never read.
//@WRITTEN 0x00491e88 SSFlyLinearState::SSFlyLinearState
SSFlyLinearState::SSFlyLinearState()
{
   maxSpeed = 0.0f;
   thrust = 0.0f;
   follow = 0.0f;
   gravity = 0.0f;
   drag = 0.0f;
   velocity.set( 0.0f, 0.0f, 0.0f );
   position.set( 0.0f, 0.0f, 0.0f );
}

//---------------------------------------------------------------------------------------------
// The speed, the thrust and the follow rate; the drag is chosen
// so the thrust balances at the speed.
//@WRITTEN 0x00491ec4 SSFlyLinearState::setSpeeds
void SSFlyLinearState::setSpeeds( float _maxSpeed, float _thrust, float _follow )
{
   maxSpeed = _maxSpeed;
   thrust = _thrust;
   follow = _follow;
   drag = thrust / ( maxSpeed * maxSpeed );
}

//---------------------------------------------------------------------------------------------
// The input turned by the orientation, then
// integrated.
//@WRITTEN 0x00491eec projectComposed
static void projectComposed( SSFlyLinearState *s, const Point3F &input, const QuatF &orientation, float dt )
{
   Point3F world;
   m_mul( input, orientation, &world );
   s->projectPoint( world, dt );
}

//---------------------------------------------------------------------------------------------
// The same with a rotation matrix.  No caller.
//@WRITTEN 0x00491f14 SSFlyLinearState::flyProjectRotated
void SSFlyLinearState::flyProjectRotated( const Point3F &input, const RMat3F &rotation, float dt )
{
   Point3F world;
   m_mul( input, rotation, &world );
   projectPoint( world, dt );
}

//---------------------------------------------------------------------------------------------
// One step of the linear state: the input is scaled
// by the thrust and the acceleration follows it (minus gravity); position and velocity advance; a
// moving camera is then slowed by drag times the velocity squared along the velocity.
//@WRITTEN 0x00491f44 SSFlyLinearState::projectPoint
void SSFlyLinearState::projectPoint( const Point3F &input, float dt )
{
   Point3F accel;
   accel = input;
   accel *= thrust;
   Point3F pull = accel;
   pull -= velocity;
   pull *= follow / maxSpeed;
   accel += pull;
   accel.z -= gravity;

   position += Point3F( velocity.x * dt + 0.5f * accel.x * dt * dt,
                           velocity.y * dt + 0.5f * accel.y * dt * dt,
                           velocity.z * dt + 0.5f * accel.z * dt * dt );
   velocity.x = accel.x * dt + velocity.x;
   velocity.y = accel.y * dt + velocity.y;
   velocity.z = accel.z * dt + velocity.z;

   Point3F v = velocity;
   if( !v.isZero() )
   {
      v.normalize();
      v.x = velocity.x * velocity.x * drag * dt * v.x;
      v.y = velocity.y * velocity.y * drag * dt * v.y;
      v.z = velocity.z * velocity.z * drag * dt * v.z;
      velocity -= v;
   }
}

//---------------------------------------------------------------------------------------------
// The orientation is the identity (an EulerF of zeros), the rest cleared.
//@WRITTEN 0x004921a4 SSFlyAngularState::SSFlyAngularState
SSFlyAngularState::SSFlyAngularState()
{
   orientation.set( EulerF( 0.0f, 0.0f, 0.0f ) );
   maxRate = 0.0f;
   thrust = 0.0f;
   follow = 0.0f;
   drag = 0.0f;
   velocity.set( 0.0f, 0.0f, 0.0f );
}

//---------------------------------------------------------------------------------------------
// The linear setter's twin on the shifted fields.
//@WRITTEN 0x004921f4 SSFlyAngularState::setRates
void SSFlyAngularState::setRates( float _maxRate, float _thrust, float _follow )
{
   maxRate = _maxRate;
   thrust = _thrust;
   follow = _follow;
   drag = thrust / ( maxRate * maxRate );
}

//---------------------------------------------------------------------------------------------
// One step of the angular state: the same
// thrust / follow / velocity update as the linear one on the input rates (no gravity), integrated
// into a rotation quaternion that is composed onto the orientation, and the same quadratic drag.
// Unlike the linear twin, the three vectors here (accel, v and the drag term) are built with the
// three-float constructor: its parameters are the three descending scalar slots before each copy.
//@WRITTEN 0x0049221c SSFlyAngularState::integrateOrientation
void SSFlyAngularState::integrateOrientation( const Point3F &input, float dt )
{
   Point3F accel( input.x, input.y, input.z );
   accel *= thrust;
   Point3F pull = accel;
   pull -= velocity;
   pull *= follow / maxRate;
   accel += pull;

   QuatF turn;
   turn.set( EulerF( velocity.x * dt + 0.5f * accel.x * dt * dt,
                     velocity.y * dt + 0.5f * accel.y * dt * dt,
                     velocity.z * dt + 0.5f * accel.z * dt * dt ) );
   QuatF composed;
   orientation = m_mul( turn, orientation, &composed );
   velocity.x = accel.x * dt + velocity.x;
   velocity.y = accel.y * dt + velocity.y;
   velocity.z = accel.z * dt + velocity.z;

   Point3F v( velocity.x, velocity.y, velocity.z );
   if( !v.isZero() )
   {
      v.normalize();
      v.x = velocity.x * velocity.x * drag * dt * v.x;
      v.y = velocity.y * velocity.y * drag * dt * v.y;
      v.z = velocity.z * velocity.z * drag * dt * v.z;
      velocity -= Point3F( v.x, v.y, v.z );
   }
}
