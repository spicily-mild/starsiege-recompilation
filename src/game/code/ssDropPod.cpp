#include <grdFile.h>
#include <ssControlAxisQueries.h>
#include <ssSubsystemQueries.h>   // the armour query leads the sensor ones
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simGame.h>
#include <simExplosion.h>
#include <g_surfac.h>
#include <forceScopeHandler.h>
#include <dropPod.h>
#include <ssVehicleClass.h>
#include <ssTags.h>

//=============================================================================================
// DropPod.

// The direction a pod falls along until a DropPodParamEvent replaces it.
Point3F gDropPodDefaultDirection( 0.25f, 0.25f, -0.9354f );

// The other parameters of the descent; DropPodParamEvent overwrites them.
float gSSDropPodStartDistance = 3000.0f;
float gSSDropPodSpeed = 400.0f;
float gSSDropPodNearRadius = 1000.0f;

extern float gSSTerrainVisibleDistance;

// The original type ids and tags this file uses, by value.
enum
{
   SS_DP_VEHICLE_TYPE_BIT   = 0x8000,
   SS_DP_EXPLOSION_TAG      = IDDTS_DROP_POD_EXPLOSION,
   SS_DP_SHAPE_NEAR_TRANS   = IDDTS_CY_DROP_POD_NEAR_T,
   SS_DP_SHAPE_NEAR_SOLID   = IDDTS_CY_DROP_POD_NEAR,
   SS_DP_SHAPE_FAR_DELTA    = 2           // + 2 when the destination is outside the near radius
};

// The vehicle's flag bit that is set for the descent (onAdd) and cleared on landing (onSimTimerEvent).
enum { SS_DP_VEHICLE_DESCENT_BIT = 0x10 };

// The force-scope handler of a manager.  An inline with a manager parameter.
static inline ForceScopeHandler *forceScopeHandler( SimManager *m )
{
   return (ForceScopeHandler *) m->findObject( SimForceScopeHandlerId );
}

//---------------------------------------------------------------------------------------------
// -- DropPod( pos, name ): the console's dropPod with a marker or x,y,z.
//
// Destination = pos.  The start is the destination minus startDistance along the parameter
// direction: position = default; position *= -gSSDropPodStartDistance; position += destination.  The
// image's transform is reset to the identity (TMat3F::identity, inlined).  hasExplicitStart = 0.
//@WRITTEN 0x004af294 DropPod::DropPod(const Point3F&,const char*)
DropPod::DropPod( const Point3F &pos, const char *name )
{
   destination = pos;
   if( name )
   {
      targetName = new char[ strlen( name ) + 1 ];
      strcpy( targetName, name );
   }
   else
      targetName = 0;
   target = 0;
   image.transform.identity();
   position = gDropPodDefaultDirection;
   position *= -gSSDropPodStartDistance;
   position += destination;
   hasExplicitStart = 0;
}

// DropPod( start, dest, name ): the console's six-coordinate dropPod.
//@WRITTEN 0x004af434 DropPod::DropPod(const Point3F&,const Point3F&,const char*)
DropPod::DropPod( const Point3F &start, const Point3F &dest, const char *name )
{
   destination = dest;
   if( name )
   {
      targetName = new char[ strlen( name ) + 1 ];
      strcpy( targetName, name );
   }
   else
      targetName = 0;
   target = 0;
   image.transform.identity();
   position = start;
   hasExplicitStart = 1;
}

//---------------------------------------------------------------------------------------------
// -- DropPod(): the persistent create's constructor.  The ghost
// fields are NOT initialised: unpackUpdate writes all three before onAdd reads them.
//@WRITTEN 0x004af594 DropPod::DropPod()
DropPod::DropPod()
{
   targetName = 0;
   target = 0;
}

// An explicit empty destructor: the implicit one would not match.

//@WRITTEN 0x004af614 DropPod::~DropPod
DropPod::~DropPod()
{
}

//---------------------------------------------------------------------------------------------
// -- onAdd.
//@WRITTEN 0x004af64c DropPod::onAdd
bool DropPod::onAdd()
{
   if( !Parent::onAdd() )
      return false;

   netFlags.clear( ScopeAlways );
   netFlags.set( Ghostable );

   imageReady = deletePending = arrived = landed = false;

   if( hasExplicitStart )
   {
      direction = destination - position;
      direction.normalize();
   }
   else
      direction = gDropPodDefaultDirection;

   if( !id )
      manager->assignId( this );
   addToSet( SimTimerSetId );

   if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
      addToSet( SimRenderSetId );

   if( manager == SimGame::get()->getManager( SimGame::SERVER ) )
   {
      forceScopeHandler( manager )
         ->forceScope( this, 600.0f );
      if( targetName )
      {
         target = dynamic_cast<SimMovement *>( manager->findObject( targetName ) );
         if( target )
         {
            deleteNotify( (SimObject *) target );
            if( ( (SimObject *) target )->getType() & SS_DP_VEHICLE_TYPE_BIT )
               ( (Vehicle *) target )->statusFlags.set( SS_DP_VEHICLE_DESCENT_BIT, true );
         }
      }
      else
         target = 0;
   }

   lastUpdateTime = lastAnimTime = manager->getCurrentTime();
   return true;
}

//---------------------------------------------------------------------------------------------
// -- onRemove: delete both shape instances (virtual destructor, flag 3), clear
// them and their threads, delete[] the name, then SimNetObject::onRemove.
//@WRITTEN 0x004af854 DropPod::onRemove
void DropPod::onRemove()
{
   delete image.translucentShape;
   image.translucentShape  = 0;
   image.translucentThread = 0;
   delete image.nonTranslucentShape;
   image.nonTranslucentShape  = 0;
   image.nonTranslucentThread = 0;
   delete [] targetName;
   targetName = 0;
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// -- onDeleteNotify: forget the vehicle, then SimObject's.
//@WRITTEN 0x004af8bc DropPod::onDeleteNotify
void DropPod::onDeleteNotify( SimObject *object )
{
   if( object == (SimObject *) target )
      target = 0;
   Parent::onDeleteNotify( object );
}

//---------------------------------------------------------------------------------------------
// -- update( animate ).  Move position along the direction for the time since
// the last update; flag the arrival and the deletion; advance the animation when asked.
//
//   arrived: once, when the pod has reached destination (the signed distance past it, measured along
//            the direction, is >= 0) -- at once on a client, on the server only once it is more
//            than 0.1 x speed past;
//   deletePending: on the server, after landing, once it is more than 50 units past and more than
//            1.0 x speed past.
//@WRITTEN 0x004af8d4 DropPod::update
void DropPod::update( bool animate )
{
   SimTime now = manager->getCurrentTime();
   float   dt  = now - lastUpdateTime;
   lastUpdateTime = now;

   position.x += gSSDropPodSpeed * direction.x * dt;
   position.y += gSSDropPodSpeed * direction.y * dt;
   position.z += gSSDropPodSpeed * direction.z * dt;

   float dist = m_dot( direction, position - destination );

   if( !arrived && dist >= 0.0f )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) != manager
          || gSSDropPodSpeed * 0.1f < dist )
         arrived = true;
   }

   if( SimGame::get()->getManager( SimGame::SERVER ) == manager
       && landed
       && dist > 50.0f
       && gSSDropPodSpeed * 1.0f < dist )
      deletePending = true;

   if( animate )
   {
      float adt = now - lastAnimTime;
      lastAnimTime = now;
      if( image.thread )
         image.thread->AdvanceTime( adt );
   }
}

//@WRITTEN 0x004afa84 DropPod::processQuery
bool DropPod::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      onQuery( SimRenderQueryImage );                               // 0x402
   }
   return Parent::processQuery( query );
}

//@WRITTEN 0x004afa9c DropPod::processEvent
bool DropPod::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimTimerEvent );                                     // 0x40a
   }
   return Parent::processEvent( event );
}

// Updates; on arrival, once, plays the landing effects: on a client an explosion at the
// destination, and wherever the vehicle is known (the server) a transform event carrying the
// vehicle's transform with its position set to the destination, processed at once, and the descent
// bit cleared again.  The pod is deleted when update flagged it.
//@WRITTEN 0x004afab4 DropPod::onSimTimerEvent
bool DropPod::onSimTimerEvent( const SimTimerEvent * )
{
   update( false );
   if( arrived && !landed )
   {
      if( SimGame::get()->getManager( SimGame::SERVER ) != manager )
      {
         SimExplosion *explosion = new SimExplosion( SS_DP_EXPLOSION_TAG, -1 );
         explosion->setPosition( destination );
         manager->addObject( explosion );
      }
      if( target )
      {
         SimObjectTransformEvent ev;
         ev.tmat = *(const TMat3F *) &target->transform;
         ev.tmat.p = destination;
         ( (SimObject *) target )->processEvent( &ev );
         if( ( (SimObject *) target )->getType() & SS_DP_VEHICLE_TYPE_BIT )
            ( (Vehicle *) target )->statusFlags.set( SS_DP_VEHICLE_DESCENT_BIT, false );
      }
      landed = true;
   }
   if( deletePending )
      deleteObject();
   return true;
}

//---------------------------------------------------------------------------------------------
// -- onSimRenderQueryImage.
//
//   1. update( true ) and seat the image at position.
//   2. Cull: the camera's forward axis (its camera-to-world row 1) dotted with position minus the
//      camera position; behind the camera (< 0) answers false.  Beyond 0.9 x the visible distance
// the
//      image is pulled in to that distance along the line of sight and scaled down to match.
//   3. Translucency as SimFire's: the surface's caps bit 0 or SimExplosion::SoftwareTranslucency.
//      When it changes, or on the first query, load the missing shape: the near
//      or the far one by whether destination is within gSSDropPodNearRadius of the camera.
//   4. hazeValue = 0; the first query aligns the rotation axis with -direction; face the camera
//      on the first query and whenever the shape's detail level is not 0, applying the scale.
//   5. Sort value, append the image to the query, imageReady.
//@WRITTEN 0x004afbe8 DropPod::onSimRenderQueryImage
bool DropPod::onSimRenderQueryImage( SimRenderQueryImage *query )
{
   TSRenderContext &rc  = *query->renderContext;
   GFXSurface      *srf = rc.getSurface();
   update( true );
   image.transform.p = position;

   const TMat3F &tcw = rc.getCamera()->getTCW();
   Point3F camAxis;
   tcw.getRow( 1, &camAxis );
   Point3F rel = position - tcw.p;
   float   dist = m_dot( camAxis, rel );
   if( dist < 0.0f )
      return false;

   float visible;
   if( gSSTerrainVisibleDistance > 0.0f )
      visible = 0.9f * gSSTerrainVisibleDistance;
   else
      visible = 0.9f * rc.getCamera()->getFarDist();

   bool  scaled = false;
   float scale;
   if( dist > visible )
   {
      scaled = true;
      scale  = visible / dist;
      rel *= scale;
      image.transform.p = rel;
      image.transform.p += tcw.p;
   }

   bool translucent = ( srf->getCaps() & 1 ) || SimExplosion::SoftwareTranslucency;
   if( !imageReady || translucent != image.drawTranslucent )
   {
      Point3F toDest = destination - tcw.p;
      bool    isNear = m_dot( toDest, toDest )
                       < gSSDropPodNearRadius * gSSDropPodNearRadius;
      if( translucent && !image.translucentShape )
         loadShape( isNear ? SS_DP_SHAPE_NEAR_TRANS : SS_DP_SHAPE_NEAR_TRANS + SS_DP_SHAPE_FAR_DELTA,
                    &image.translucentShape, &image.translucentThread );
      else if( !translucent && !image.nonTranslucentShape )
         loadShape( isNear ? SS_DP_SHAPE_NEAR_SOLID : SS_DP_SHAPE_NEAR_SOLID + SS_DP_SHAPE_FAR_DELTA,
                    &image.nonTranslucentShape, &image.nonTranslucentThread );
      image.setTranslucent( translucent );
   }

   image.hazeValue = 0;
   if( !imageReady )
   {
      image.setRotationAxis( -direction );
   }
   if( !imageReady || image.shape->getDetailLevel() )
   {
      image.faceCamera( rc, true );
      if( scaled )
      {
         image.transform.m[0][0] *= scale;
         image.transform.m[0][1] *= scale;
         image.transform.m[0][2] *= scale;
         image.transform.m[1][0] *= scale;
         image.transform.m[1][1] *= scale;
         image.transform.m[1][2] *= scale;
         image.transform.m[2][0] *= scale;
         image.transform.m[2][1] *= scale;
         image.transform.m[2][2] *= scale;
         image.transform.flags |= RMat3F::Matrix_HasScale;
      }
   }
   image.setSortValue( rc.getCamera() );
   query->image[ query->count++ ] = &image;
   imageReady = true;
   return true;
}

//---------------------------------------------------------------------------------------------
// -- loadShape: SimFire::getShape's first half.  The shape is resolved through
// the tag dictionary, loaded, instanced
// and given a thread; the local Resource is released on the way out.
//@WRITTEN 0x004affd8 DropPod::loadShape
void DropPod::loadShape( int shapeTag, TSShapeInstance **ppShape, TSShapeInstance::Thread **ppThread )
{
   ResourceManager *rm = SimResource::get( manager );
   const char *shapeName = SimTagDictionary::getString( manager, shapeTag );
   Resource<TSShape> hShape = rm->load( shapeName );
   *ppShape  = new TS::ShapeInstance( hShape, *rm );
   *ppThread = ( *ppShape )->CreateThread();
}

IMPLEMENT_PERSISTENT_TAG( DropPod, DropPodPersTag );

// Ignores the mask entirely, so a DropPod ghost update is all-or-nothing.
//@WRITTEN 0x004b007c DropPod::packUpdate
DWORD DropPod::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   mask;

   stream->write( 12, (void *) &destination );
   stream->write( 12, (void *) &position );
   stream->writeFlag( hasExplicitStart );

   return 0;
}

// Reads the whole record; there is no parent call.
//@WRITTEN 0x004b00c4 DropPod::unpackUpdate
void DropPod::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   gm;

   stream->read( 12, (void *) &destination );
   stream->read( 12, (void *) &position );
   hasExplicitStart = stream->readFlag();
}

//=============================================================================================
// DropPodParamEvent.

IMPLEMENT_PERSISTENT_TAG( DropPodParamEvent, 0x470 );

// write(12, &direction), then the three floats through by-value write(4)s.
// NO SimEvent::pack: the original body never calls the base.
//@WRITTEN 0x004b0134 DropPodParamEvent::pack
void DropPodParamEvent::pack( SimManager *, Net::PacketStream *, BitStream *bstream )
{
   bstream->write( 12, (void *) &direction );
   bstream->write( startDistance );
   bstream->write( speed );
   bstream->write( nearRadius );
}

// the mirror, four read()s into the fields, NO SimEvent::unpack; then the
// address is set to object 0x275 (629) on the local manager (pObject 0, managerId 0).
//@WRITTEN 0x004b019c DropPodParamEvent::unpack
void DropPodParamEvent::unpack( SimManager *manager, Net::PacketStream *, BitStream *bstream )
{
   // stable build: only a server sends DropPodParamEvent (the drop pod console command, to each rep; at a server the receiver would take the client's parameters); a stock client's copy of the
   // command addresses ids it holds no stream to.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 430
   bstream->read( 12, (void *) &direction );
   bstream->read( &startDistance );
   bstream->read( &speed );
   bstream->read( &nearRadius );
   address.set( 0x275 );
}

