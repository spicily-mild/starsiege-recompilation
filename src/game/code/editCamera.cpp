//
// editCamera.cpp -- SimCameraEdit.
// Declaration, layout and class evidence: fear/inc/editCamera.h.  Ported from Tribes' EditCamera.
//
// Compiler- AND macro-GENERATED instances (no written-marker, listed so they are not mistaken for
// owed work): getClass (IMPLEMENT_PERSISTENT), the TaggedClass static initialiser
// (tag 'PERS', name "SimCameraEdit") and its exit, the TaggedClass<T>
// create/dump/initFields/dtor instances, and the SimContainer findObject<T> comdef that
// onAdd calls (simBase.h's template, first emitted by the orbit-camera module).
//

#include <grdFile.h>
#include <sim.h>

#pragma warn -inl
#pragma warn -aus

#include <simAction.h>
#include <simEv.h>
#include <simCamera.h>
#include <simResource.h>
#include <simTerrain.h>
#include <m_collision.h>
#include <console.h>
#include <editCamera.h>
#include <ssActionCoordinator.h>
#include <ssTags.h>

extern float gSSCameraFarPlaneOverride;

#define MAX_PITCH       1.3962
#define MIN_INTERVAL    0.033
#define RADIUS          1.75f       // 0x3fe00000: the sphere radius and the box half-extent


IMPLEMENT_PERSISTENT( SimCameraEdit );

//---------------------------------------------------------------------------------------------
// The constructor.  SimMovement, the sphere image, the Resource and the flags; then the body: the
// object id is preset to 0x28f (655), the camera sits at the origin pitched -0.65 with yaw 1.81, and
// the collision mask is 0x3200.
//@WRITTEN 0x0040ca58 SimCameraEdit::SimCameraEdit
SimCameraEdit::SimCameraEdit()
{
   id = 0x28f;
   lastUpdate = 0;
   actionMap = 0;
   movement.pos.set( 0, 0, 0 );
   movement.vel.set( 0, 0, 0 );
   rotation.pos.set( -0.65f, 0, 1.81f );
   rotation.vel.set( 0, 0, 0 );
   throttle.set( 0, 0, 0 );

   collisionMask = 0x3200;
   collisionImage.radius = RADIUS;
   collisionImage.center.set( 0.0f, 0.0f, 0.0f );
   boundingBox.fMin.set( -RADIUS, -RADIUS, -RADIUS );
   boundingBox.fMax.set( +RADIUS, +RADIUS, +RADIUS );
   flags.clear();
}

//---------------------------------------------------------------------------------------------
// The destructor.  Only the Resource (unlock) and the sphere image have destructors; then ~SimMovement.
//@WRITTEN 0x0040cb94 SimCameraEdit::~SimCameraEdit
SimCameraEdit::~SimCameraEdit()
{
}

//---------------------------------------------------------------------------------------------
// The camera clocks itself: dt is the manager time since the last update (at least
// MIN_INTERVAL), the two linear movers advance, the transform is rebuilt from the rotation and the
// position, and the velocity is the throttle in the rotated frame.  Then the camera is kept $alt
// (default 1.0) above the terrain under it.
//@WRITTEN 0x0040cbec SimCameraEdit::update
void SimCameraEdit::update()
{
   float dt = manager->getCurrentTime() - lastUpdate;
   lastUpdate += dt;
   if( dt < MIN_INTERVAL )
      dt = MIN_INTERVAL;

   movement.update( dt );
   rotation.update( dt );

   TMat3F mat;
   mat.set( EulerF( rotation.pos.x, rotation.pos.y, rotation.pos.z ), movement.pos );
   setPosition( mat );
   movement.pos = getTransform().p;

   RMat3F mrot;
   mrot.set( EulerF( rotation.pos.x, rotation.pos.y, rotation.pos.z ) );
   Vector3F vel = throttle;
   m_mul( vel, mrot, &movement.vel );

   float height = 0;
   bool  onTerrain = false;
   SimTerrain *terrain =
      dynamic_cast<SimTerrain *>( manager->findObject( SimTerrainId ) );
   if( terrain )
   {
      CollisionSurface info;
      if( terrain->getSurfaceInfo( Point2F( getTransform().p.x, getTransform().p.y ), &info ) )
      {
         height = info.position.z;
         onTerrain = true;
      }
   }

   float alt = Console->getFloatVariable( "alt", 1.0f );
   if( getTransform().p.z - height < alt && onTerrain )
   {
      Point3F pos = getPos();
      pos.z = alt + height;
      setPos( pos );
   }
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0040cec4 SimCameraEdit::getPos
const Point3F &SimCameraEdit::getPos()
{
   return getTransform().p;
}

//---------------------------------------------------------------------------------------------
// The transform keeps its rotation and takes the position; the mover follows.
//@WRITTEN 0x0040cecc SimCameraEdit::setPos
void SimCameraEdit::setPos( Point3F pos )
{
   TMat3F mat = getTransform();
   mat.p = pos;
   setPosition( mat );
   movement.pos = pos;
}

//---------------------------------------------------------------------------------------------
// Load "editCamera.sae" once (findObject(2)'s ResourceManager, load(name,
// true)) and push it on the action handler with this object.
//@WRITTEN 0x0040cf70 SimCameraEdit::loadActionMap
void SimCameraEdit::loadActionMap()
{
   if( !actionMap.operator bool() )
      actionMap = SimResource::get( manager )->load( "editCamera.sae", true );
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->push( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// Pop this object's action map if one is loaded.
//@WRITTEN 0x0040d02c SimCameraEdit::popActionMap
void SimCameraEdit::popActionMap()
{
   if( actionMap.operator bool() )
      SimActionHandler::find( manager )->pop( this, actionMap );
}

//---------------------------------------------------------------------------------------------
// Any argument loads and pushes the editor map (argv[0] is not read); two or more
// place the camera at up to three "%f" coordinates.
//@WRITTEN 0x0040d080 SimCameraEdit::processArguments
bool SimCameraEdit::processArguments( int argc, const char **argv )
{
   if( argc >= 1 )
      loadActionMap();

   if( argc >= 2 )
   {
      float f[ 3 ];
      memset( f, 0, sizeof( f ) );
      for( int i = 0; i < argc - 1 && i < 3; i++ )
         sscanf( argv[ i + 1 ], "%f", &f[ i ] );
      setPos( Point3F( f[ 0 ], f[ 1 ], f[ 2 ] ) );
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// Joins the camera-mount set (0x17 = SimCameraMountSetId), takes an id when the
// preset one was cleared, starts its clock and enters the root container.  No connection test.
//@WRITTEN 0x0040d128 SimCameraEdit::onAdd
bool SimCameraEdit::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   addToSet( SimCameraMountSetId );
   if( id == 0 )
      manager->assignId( this, 0 );
   lastUpdate = manager->getCurrentTime();

   SimContainer *root = findObject( manager, SimRootContainerId, root );
   root->addObject( this );
   return true;
}

//---------------------------------------------------------------------------------------------
// Take the previous camera's position and orientation when it answers a transform
// query.  (SimCameraMountEvent::prevCamera.)
//@WRITTEN 0x0040d18c SimCameraEdit::mountFrom
void SimCameraEdit::mountFrom( SimObject *prevCamera )
{
   if( prevCamera == 0 )
      return;
   SimObjectTransformQuery query;
   if( prevCamera->processQuery( &query ) )
   {
      setPos( query.tmat.p );
      EulerF rot;
      query.tmat.angles( &rot );
      rotation.pos.set( rot.x, rot.y, rot.z );
   }
}

//---------------------------------------------------------------------------------------------
// Clear the three modifiers, in the flags and in the console.
//@WRITTEN 0x0040d214 SimCameraEdit::resetSystemKeys
void SimCameraEdit::resetSystemKeys()
{
   flags &= ~( Mod1 | Mod2 | Mod3 );
   Console->setBoolVariable( "$ME::Mod1", false );
   Console->setBoolVariable( "$ME::Mod2", false );
   Console->setBoolVariable( "$ME::Mod3", false );
}

//---------------------------------------------------------------------------------------------
// Mount: take the previous camera's place, push the map, name this the "Camera",
// clear the modifiers, go active.  Unmount: pop, clear, go inactive.  A transform event moves and
// turns the camera.  Actions are ignored while inactive; otherwise they set the throttle (scaled by
// $ME::CameraMoveSpeed, x $ME::CameraTurboSpeed in turbo; $ME::CameraRotateSpeed is read and not
// used) or turn the camera, and the camera then advances.  Anything else goes to the parent.
//@WRITTEN 0x0040d250 SimCameraEdit::processEvent
bool SimCameraEdit::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimCameraMountEventType:
         mountFrom( ( (const SimCameraMountEvent *) event )->prevCamera );
         loadActionMap();
         Console->setVariable( "Camera", getName() );
         resetSystemKeys();
         flags.set( Active );
         return true;

      case SimCameraUnmountEventType:
         popActionMap();
         resetSystemKeys();
         flags.clear( Active );
         return true;

      case SimObjectTransformEventType:
      {
         const SimObjectTransformEvent *ev = (const SimObjectTransformEvent *) event;
         setPos( ev->tmat.p );
         EulerF rot;
         ev->tmat.angles( &rot );
         rotation.pos.set( rot.x, rot.y, rot.z );
         return true;
      }

      case SimActionEventType:
      {
         if( !flags.test( Active ) )
            return true;
         const SimActionEvent *ep = (const SimActionEvent *) event;

         float moveSpeed = Console->getFloatVariable( "$ME::CameraMoveSpeed", 100.0f );
         float rotateSpeed = Console->getFloatVariable( "$ME::CameraRotateSpeed", 1.5f );
         float turboSpeed = Console->getFloatVariable( "$ME::CameraTurboSpeed", 5.0f );
         moveSpeed *= flags.test( Turbo ) ? turboSpeed : 1.0f;

         switch( ep->action )
         {
            case IDACTION_SPEED:
            case IDACTION_MOVE_Y:
               throttle.y = ep->fValue * moveSpeed;
               break;
            case IDACTION_MOVE_X:
               throttle.x = ep->fValue * moveSpeed;
               break;
            case IDACTION_MOVE_Z:
               throttle.z = ep->fValue * moveSpeed;
               break;
            case IDACTION_PITCH:
            {
               Point3F &rot = rotation.pos;
               rot.x += ep->fValue;
               if( rot.x < -MAX_PITCH )
                  rot.x = -MAX_PITCH;
               if( rot.x > MAX_PITCH )
                  rot.x = MAX_PITCH;
               break;
            }
            case IDACTION_YAW:
               rotation.pos.z += ep->fValue;
               break;
            case IDACTION_TURBO:
               flags.toggle( Turbo );
               break;
            case IDACTION_ME_MOD1:
               Console->setBoolVariable( "$ME::Mod1", ep->fValue == 1.0f );
               flags.set( Mod1, ep->fValue == 1.0f );
               break;
            case IDACTION_ME_MOD2:
               Console->setBoolVariable( "$ME::Mod2", ep->fValue == 1.0f );
               flags.set( Mod2, ep->fValue == 1.0f );
               break;
            case IDACTION_ME_MOD3:
               Console->setBoolVariable( "$ME::Mod3", ep->fValue == 1.0f );
               flags.set( Mod3, ep->fValue == 1.0f );
               break;
         }
         update();
         return true;
      }
   }
   return Parent::processEvent( event );
}

//---------------------------------------------------------------------------------------------
// The camera query advances the camera and answers fov 0.6, near 0.4, far (the
// override when > 0, else 1e7) and the transform re-orthonormalised, then the coordinator's fade
// is applied to the answer.  The transform query answers the transform; the collision-image query
// answers the one sphere at the transform.
//@WRITTEN 0x0040d5c0 SimCameraEdit::processQuery
bool SimCameraEdit::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SimCameraQueryType:
      {
         update();
         SimCameraQuery *qp = (SimCameraQuery *) query;
         qp->cameraInfo.fov       = 0.6f;
         qp->cameraInfo.nearPlane = 0.4f;
         qp->cameraInfo.farPlane  = ( gSSCameraFarPlaneOverride > 0.0f )
                                    ? gSSCameraFarPlaneOverride
                                    : 1.0e7f;
         qp->cameraInfo.tmat = getTransform();
         qp->cameraInfo.tmat.normalize();
         findHudObject( manager )->refreshCanvasGeometry( &qp->cameraInfo );
         return true;
      }
      case SimObjectTransformQueryType:
      {
         SimObjectTransformQuery *q = (SimObjectTransformQuery *) query;
         q->tmat = getTransform();
         return true;
      }
      case SimCollisionImageQueryType:
      {
         SimCollisionImageQuery *qp = (SimCollisionImageQuery *) query;
         qp->count = 1;
         qp->image[ 0 ] = &collisionImage;
         collisionImage.transform = getTransform();
         return true;
      }
   }
   return Parent::processQuery( query );
}

//---------------------------------------------------------------------------------------------
// Any object this camera watches going away sends the view back to the player.
//@WRITTEN 0x0040d808 SimCameraEdit::onDeleteNotify
void SimCameraEdit::onDeleteNotify( SimObject *object )
{
   Console->evaluate( "focusCamera(\"player\");", true, 0, 0 );
   Parent::onDeleteNotify( object );
}
