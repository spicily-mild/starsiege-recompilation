
#include <grdFile.h>   // the pool starts .dtb .dtf .sae
#include <simAction.h>
#include <simResource.h>
#include <simCamera.h>
#include <console.h>
#include <soundFX.h>
#include <ssActionCoordinator.h>
#include <cameraEvents.h>
#include <simCameraPathRep.h>
#include <simCameraSpline.h>

extern float gSSCameraFarPlaneOverride;

#define SS_SPLINE_EVENT_MANAGER_ID     0x800

#define SS_SPLINE_FOV         0.6f         // onAdd
#define SS_SPLINE_NEAR        0.4f
#define SS_SPLINE_STEP        0.06666667f

// A counter: the trail marker is dropped when it is 0, and it counts 0..15.
static Int32 sSplineTrailCounter = 0;

//---------------------------------------------------------------------------------------------
// The Catmull-Rom sample the span cache inlines seven times (three position components, four
// orientation components), the arguments copied to the frame as the original inline does:
//     0.5 * ( ((-p0 + 3 p1 - 3 p2 + p3) t^3 + (2 p0 - 5 p1 + 4 p2 - p3) t^2 + (-p0 + p2) t) + 2 p1 )
// with t^2 and t^3 computed first.
static inline float splineCatmullRom( float p0, float p1, float p2, float p3, float t )
{
   float t2 = t * t;
   float t3 = t2 * t;
   return ( ( -p0 + 3.0f * p1 - 3.0f * p2 + p3 ) * t3
            + ( 2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 ) * t2
            + ( -p0 + p2 ) * t
            + 2.0f * p1 ) * 0.5f;
}

//---------------------------------------------------------------------------------------------
// SimObject, then the segment vector, the action-map Resource;
// the vtable is installed after the base's constructor.
//@WRITTEN 0x00493ef8 SimCameraSpline::SimCameraSpline
SimCameraSpline::SimCameraSpline()
 : segments( 5 )
{
}

//---------------------------------------------------------------------------------------------
// The old path's notify link is dropped; a null target takes
// the camera out of the timer set.  A path needs two waypoints at least (else the camera lets go
// again); a good one restarts the walk -- the speed and the distances cleared, the first span cached,
// the camera joining the timer set and taking the clock.
//@WRITTEN 0x00493f24 SimCameraSpline::setWatchedTarget
void SimCameraSpline::setWatchedTarget( SimObject *target )
{
   if( path )
      clearNotify( path );
   path = target;
   if( path == 0 )
   {
      removeFromSet( SimTimerSetId );
      return;
   }
   deleteNotify( path );
   waypointCount = (Int32 *) ( (UInt8 *) &( (SimCameraPathRep *) path )->waypoints );
   if( *waypointCount < 2 )
   {
      setWatchedTarget( 0 );
      return;
   }
   speed = 0.0f;
   segmentDistance = 0.0f;
   spanDistance = 0.0f;
   cacheSegments( 0 );
   unreadWord = 0;
   addToSet( SimTimerSetId );
   lastTime = manager->getCurrentTime();
}

//---------------------------------------------------------------------------------------------
// Load "spline.sae" once (the old Resource is unlocked by
// the assignment) and push it on the action handler with this object.
//@WRITTEN 0x00493fcc SimCameraSpline::loadActionMap
void SimCameraSpline::loadActionMap()
{
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "spline.sae", true );
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->push( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// Pop this object's action map if one is loaded.
//@WRITTEN 0x00494088 SimCameraSpline::popActionMap
void SimCameraSpline::popActionMap()
{
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->pop( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// No path and no spans; the camera at the origin with the identity orientation and a
// field of view of 0.6; it joins the camera-mount set (0x17).
//@WRITTEN 0x004940dc SimCameraSpline::onAdd
bool SimCameraSpline::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   path = 0;
   waypointCount = 0;
   position.set( 0.0f, 0.0f, 0.0f );
   orientation.set( 0.0f, 0.0f, 0.0f, 1.0f );
   fov = SS_SPLINE_FOV;
   addToSet( SimCameraMountSetId );
   return true;
}

//---------------------------------------------------------------------------------------------
// The five events: the action event (answered false), mount, remount, unmount and the
// timer tick.  Unknown events answer false; the parent is not asked.
//@WRITTEN 0x00494140 SimCameraSpline::processEvent
bool SimCameraSpline::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimActionEventType:
         return onActionEvent();
      case SimCameraMountEventType:
         return onMount( (const SimCameraMountEvent *) event );
      case SimCameraRemountEventType:
         return onRemount( (const SimCameraRemountEvent *) event );
      case SimCameraUnmountEventType:
         return onUnmount();
      case SimTimerEventType:
         return onTimer();
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// Called from processEvent and nowhere else.
//@WRITTEN 0x0049418c SimCameraSpline::onActionEvent
bool SimCameraSpline::onActionEvent()
{
   return false;
}

// The mount event: the $Camera variable names this camera, the action map is loaded, and the path
// the event carries is watched.
//@WRITTEN 0x00494190 SimCameraSpline::onMount
bool SimCameraSpline::onMount( const SimCameraMountEvent *event )
{
   Console->setVariable( "Camera", getName() );
   loadActionMap();
   setWatchedTarget( dynamic_cast<SimCameraPathRep *>( event->data ) );
   return true;
}

//@WRITTEN 0x004941e8 SimCameraSpline::onRemount
bool SimCameraSpline::onRemount( const SimCameraRemountEvent *event )
{
   setWatchedTarget( dynamic_cast<SimCameraPathRep *>( event->data ) );
   return true;
}

//---------------------------------------------------------------------------------------------
// The unmount event: the action map popped, the
// path let go.
//@WRITTEN 0x00494224 SimCameraSpline::onUnmount
bool SimCameraSpline::onUnmount()
{
   popActionMap();
   setWatchedTarget( 0 );
   return true;
}

//---------------------------------------------------------------------------------------------
// The timer tick: the speed eases toward the span's rate,
// the camera advances, and with $trail on a SimMarker is registered every sixteenth tick and handed
// the camera's place and orientation.
//@WRITTEN 0x0049423c SimCameraSpline::onTimer
bool SimCameraSpline::onTimer()
{
   speed = speed * 0.95f + rate * 0.05f;
   advance();
   if( Console->getBoolVariable( "trail", false ) && sSplineTrailCounter == 0 )
   {
      SimMarker *marker = new SimMarker;
      manager->registerObject( marker );
      SimObjectTransformEvent event;
      event.tmat.set( orientation, position );
      marker->processEvent( &event );
   }
   sSplineTrailCounter = ( sSplineTrailCounter + 1 ) & 0xf;
   return true;
}

//---------------------------------------------------------------------------------------------
// The watched path going away lets the camera forget it (it is not put out of the
// timer set).
//@WRITTEN 0x00494338 SimCameraSpline::onDeleteNotify
void SimCameraSpline::onDeleteNotify( SimObject *object )
{
   if( object == path )
      path = 0;
}

//---------------------------------------------------------------------------------------------
// The camera query steps the camera and answers the listener view; the transform query
// answers the camera's place.
//@WRITTEN 0x0049434c SimCameraSpline::processQuery
bool SimCameraSpline::processQuery( SimQuery *query )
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
// The camera advances; the query is answered with the
// camera's field of view, near 0.4, far (the override when > 0, else 1e7) and its transform
// (position, orientation), re-orthonormalised; the coordinator's fade is applied and the sound
// listener follows with no velocity.
//@WRITTEN 0x0049436c SimCameraSpline::onCameraQuery
bool SimCameraSpline::onCameraQuery( SimCameraQuery *query )
{
   advance();
   query->cameraInfo.fov       = fov;
   query->cameraInfo.nearPlane = SS_SPLINE_NEAR;
   query->cameraInfo.farPlane  = ( gSSCameraFarPlaneOverride > 0.0f )
                                 ? gSSCameraFarPlaneOverride
                                 : 1.0e7f;
   TMat3F &m = query->cameraInfo.tmat;
   QuatF &q = orientation;
   const Point3F &pos = position;
   m.p = pos;
   q.makeMatrix( &m );
   m.flags |= TMat3F::Matrix_HasTranslation;
   query->cameraInfo.tmat.flags |= TMat3F::Matrix_HasRotation | TMat3F::Matrix_HasTranslation;
   query->cameraInfo.tmat.normalize();
   findHudObject( manager )->refreshCanvasGeometry( &query->cameraInfo );
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( sfx )
      sfx->setListenerTransform( query->cameraInfo.tmat, Point3F( 0.0f, 0.0f, 0.0f ) );
   return true;
}

//---------------------------------------------------------------------------------------------
// Position from the camera, rotation from the
// orientation, the rotation and translation flags raised.
//@WRITTEN 0x004945a0 SimCameraSpline::onTransformQuery
bool SimCameraSpline::onTransformQuery( SimObjectTransformQuery *query )
{
   TMat3F &m = query->tmat;
   QuatF &q = orientation;
   const Point3F &pos = position;
   m.p = pos;
   q.makeMatrix( &m );
   m.flags |= TMat3F::Matrix_HasTranslation;
   query->tmat.flags |= TMat3F::Matrix_HasRotation | TMat3F::Matrix_HasTranslation;
   return true;
}

//---------------------------------------------------------------------------------------------
// Cache the span starting at `start` (the first
// waypoint when null): the four waypoints around it (previous, first, last, one after), the
// orientations of the span's two ends made the short way round, and the Catmull-Rom curve through
// them sampled in steps of 1/15 into the segment vector, each point's length the distance to the
// next; the span's rate, place, orientation and field of view are taken from its first waypoint, and
// a SplineUpdateEvent naming the span's index + 1 is posted to the path's id in the packet-stream
// manager (0x800).
//@WRITTEN 0x004945d4 SimCameraSpline::cacheSegments
void SimCameraSpline::cacheSegments( SimCameraWaypoint::Data *start )
{
   node = start ? start : ((SimCameraPathRep *) path)->getNextPathNode( 0 );
   SimCameraWaypoint::Data *before = ((SimCameraPathRep *) path)->getPreviousPathNode( &node->position );
   nextNode = ((SimCameraPathRep *) path)->getNextPathNode( &node->position );
   SimCameraWaypoint::Data *after = ((SimCameraPathRep *) path)->getNextPathNode( &nextNode->position );

   Point3F p0, p1, p2, p3;
   QuatF   q0, q1, q2, q3;
   p0 = before->position;
   p1 = node->position;
   p2 = nextNode->position;
   p3 = after->position;
   q0 = before->orientation;
   q1 = node->orientation;
   q2 = nextNode->orientation;
   q3 = after->orientation;
   if( q1.dot( q2 ) < 0.0f )
   {
      q2.x = -q2.x;
      q2.y = -q2.y;
      q2.z = -q2.z;
      q2.w = -q2.w;
   }

   segments.clear();
   spanLength = 0.0f;
   for( float j = 0.0f; j <= 1.0f; j += SS_SPLINE_STEP )
   {
      Point3F sample;
      sample.x = splineCatmullRom( p0.x, p1.x, p2.x, p3.x, j );
      sample.y = splineCatmullRom( p0.y, p1.y, p2.y, p3.y, j );
      sample.z = splineCatmullRom( p0.z, p1.z, p2.z, p3.z, j );
      QuatF turn;
      turn.x = splineCatmullRom( q0.x, q1.x, q2.x, q3.x, j );
      turn.y = splineCatmullRom( q0.y, q1.y, q2.y, q3.y, j );
      turn.z = splineCatmullRom( q0.z, q1.z, q2.z, q3.z, j );
      turn.w = splineCatmullRom( q0.w, q1.w, q2.w, q3.w, j );
      turn.normalize();

      if( segments.size() > 0 )
      {
         float length;
         Point3F gap = segments.last().position;
         length = ( gap -= sample ).len();
         segments.last().length = length;
         spanLength += length;
      }
      segments.increment();
      segments.last().position = sample;
      segments.last().orientation = turn;
   }

   rate = node->rate;
   position = node->position;
   orientation = node->orientation;
   fov = node->fov;
   segment = &segments[ 0 ];

   SplineUpdateEvent *event = new SplineUpdateEvent;
   event->address.set( ( (SimCameraPathRep *) path )->netId, SS_SPLINE_EVENT_MANAGER_ID );
   event->node = ((SimCameraPathRep *) path)->findPathNodeNearestPoint( &nextNode->position ) + 1;
   manager->postCurrentEvent( event );
}

//---------------------------------------------------------------------------------------------
// With a path, and the clock having moved: the
// segment and span distances advance by the elapsed time times the speed; each time the segment is
// used up the camera steps to the next, and at the last point of a span the next span is cached
// (the span distance wrapping by the span's length).  The camera's place is then the blend of the
// current segment's point and the next one's by the distance into it, its orientation the quaternion
// interpolation of the two, and its field of view the blend of the span's end waypoints' by the
// distance into the span.
//@WRITTEN 0x004951a0 SimCameraSpline::advance
void SimCameraSpline::advance()
{
   if( path == 0 )
      return;
   float now = manager->getCurrentTime();
   float dt = now - lastTime;
   if( IsZero( dt ) )
      return;

   float step = dt * speed;
   segmentDistance += step;
   spanDistance += step;
   while( segmentDistance >= segment->length )
   {
      segmentDistance -= segment->length;
      segment++;
      if( segment == &segments.last() )
      {
         spanDistance -= spanLength;
         cacheSegments( ((SimCameraPathRep *) path)->getNextPathNode( &node->position ) );
      }
   }

   SegmentPt *from = segment;
   SegmentPt *to = from;
   to++;
   float t = segmentDistance / from->length;
   position.interpolate( from->position, to->position, t );
   orientation.interpolate( segment->orientation, to->orientation, t );
   t = spanDistance / spanLength;
   fov = ( 1.0f - t ) * node->fov + nextNode->fov * t;
   lastTime = now;
}
