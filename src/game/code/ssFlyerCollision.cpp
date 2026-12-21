#include <ssControlAxisQueries.h>    // the header statics lead the module, in the original order
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <flyer.h>
#include <simGame.h>
#include <ssFlyerCollisionBasis.h>
#include <ssShapeNodes.h>
#include <aiBayesNet.h>
#include <m_domain.h>   // stable build: math-domain guards
#line 10

class SSFlInstanceAccess : public TS::ShapeInstance
{
public:
   static TS::ObjectInstance *firstObjectOfFirstNode( TS::ShapeInstance *i )
   {
      return ( (SSFlInstanceAccess *) i )->fNodeInstanceList[ 0 ]->fObjectList[ 0 ];
   }
   static NodeInstance *nodeInstance( TS::ShapeInstance *i, Int32 node )
   {
      return ( (SSFlInstanceAccess *) i )->fNodeInstanceList[ node ];
   }
   static TS::Shape *shape( TS::ShapeInstance *i )
   {
      return (TS::Shape *) ( (SSFlInstanceAccess *) i )->fpShape;
   }
};

static Vector<int> g_ssFlRegionScratch;

// The surface is a plane when the object's type has either bit: 0x2000 is StaticInterior::ObjectType, 0x1000 its neighbour.
enum { SS_FLYER_COLLISION_PLANE_TYPE_A = 0x2000, SS_FLYER_COLLISION_PLANE_TYPE_B = 0x1000, SS_FLYER_COLLISION_MESSAGE = 0x15 };

//@WRITTEN 0x0043ad40 Flyer::processCollision
bool Flyer::processCollision( MovementInfo *info )
{
   bool changed = false;
   for( int i = 0; i < info->collisionList.size(); ++i )
   {
      CollisionSurfaceList &surfaces = info->collisionList[ i ].surfaces;
      SimObject *object = info->collisionList[ i ].object;
      const bool plane = object && ( ( object->getType() & SS_FLYER_COLLISION_PLANE_TYPE_A ) ||
                                     ( object->getType() & SS_FLYER_COLLISION_PLANE_TYPE_B ) );
      for( int j = 0; j < surfaces.size(); ++j )
      {
         CollisionSurface &surface = surfaces[ j ];
         if( !( surface.distance >= 0.0f ) )
            continue;
         Point3F point;
         Point3F normal;
         m_mul( surface.normal, (const RMat3F &) surfaces.tWorld, &normal );
         if( plane && !( normal.z >= 0.9f ) )
            continue;
         if( m_dot( lVelocity, normal ) > 0.0f )
            continue;
         if( grounded )
         {
            *info->target = transform;
            lVelocity.set();
            aVelocity.set();
            orientationGate = true;
            movementFlags.set( AtRest );
            return true;
         }
         m_mul( surface.position, surfaces.tWorld, &point );
         if( resolveCollisionSurface( &point, &normal, info ) )
            changed = true;
      }
   }
   if( changed )
   {
      static_cast<RMat3F &>( *info->target ) = static_cast<const RMat3F &>( *info->collision );
      info->target->p = lVelocity;
      info->target->p *= timeSlice - info->startTime;
      info->target->p += info->transform->p;
      return true;
   }
   return false;
}

//@WRITTEN 0x0043afb0 sortThreeByHeight
void flyerSortCollisionBasis(SSFlyerCollisionBasis **first,
                               SSFlyerCollisionBasis **second,
                               SSFlyerCollisionBasis **third)
{
   SSFlyerCollisionBasis *a = *first;
   SSFlyerCollisionBasis *b = *second;
   if (a->absoluteProjection > b->absoluteProjection) {
      SSFlyerCollisionBasis *t = a;
      *first = b;
      *second = t;
   }
   SSFlyerCollisionBasis *c = *second;
   SSFlyerCollisionBasis *d = *third;
   if (c->absoluteProjection > d->absoluteProjection) {
      SSFlyerCollisionBasis *t = c;
      *second = d;
      *third = t;
      if ((*first)->absoluteProjection > (*second)->absoluteProjection) {
         SSFlyerCollisionBasis *t2 = *first;
         *first = *second;
         *second = t2;
      }
   }
}

//@WRITTEN 0x0043aff8 buildBankedOrientation
bool SSFlyerCollisionBasis::flyerBuildCollisionBasis( Point3F *normal,
                                RMat3F *matrix, float force, float projection )
{
   float cosine;
   float len;
   float scale;
   if (extent > projection || absoluteProjection > 0.95f) {
      Point3F first;
      first = *normal;
      Point3F second;
      matrix->getRow((axisIndex + 1) % 3, &second);
      Point3F third;
      matrix->getRow((axisIndex + 2) % 3, &third);
      if (signedProjection < 0.0f) first *= -1.0f;
      Point3F cross;
      m_cross(first, second, &cross);
      len = cross.len();
      scale = 1.0f / len;
      cross.x = scale * cross.x;
      cross.y = scale * cross.y;
      cross.z = scale * cross.z;
      if (m_dot(third, cross) < 0.0f) cross *= -1.0f;
      third = cross;
      m_cross(first, third, &cross);
      if (m_dot(second, cross) < 0.0f) cross *= -1.0f;
      second = cross;
      matrix->setRow(axisIndex, first);
      matrix->setRow((axisIndex + 1) % 3, second);
      matrix->setRow((axisIndex + 2) % 3, third);
      return extent > projection;
   }
   if (signedProjection < 0.0f) direction *= -1.0f;
   float denominator = (projection - extent) + force;
   float fraction = force / denominator;
   Point3F axis;
   m_cross(*normal, direction, &axis);
   float axisLength = axis.len();
   float axisScale = 1.0f / axisLength;
   axis.x = axisScale * axis.x;
   axis.y = axisScale * axis.y;
   axis.z = axisScale * axis.z;
   cosine = 1.0f - (1.0f - m_dot(direction, *normal)) * fraction;
   AngAxisF rotation(axis, m_acosSafe(cosine));   // stable build: domain guard, no Borland math-error box (m_domain.h)
   RMat3F rotationMatrix;
   rotation.makeMatrix(&rotationMatrix);
   RMat3F previous = *matrix;
   m_mul(previous, rotationMatrix, matrix);
   Point3F x;
   matrix->getColumn(0, &x);
   Point3F y;
   matrix->getColumn(1, &y);
   Point3F z;
   m_cross(x, y, &z);
   m_cross(z, x, &y);
   float xLength = x.len();
   float xScale = 1.0f / xLength;
   x.x = xScale * x.x;
   x.y = xScale * x.y;
   x.z = xScale * x.z;
   float yLength = y.len();
   float yScale = 1.0f / yLength;
   y.x = yScale * y.x;
   y.y = yScale * y.y;
   y.z = yScale * y.z;
   float zLength = z.len();
   float zScale = 1.0f / zLength;
   z.x = zScale * z.x;
   z.y = zScale * z.y;
   z.z = zScale * z.z;
   matrix->setColumn(0, x);
   matrix->setColumn(1, y);
   matrix->setColumn(2, z);
   matrix->flags &= ~RMat3F::Matrix_HasScale;
   return false;
}

//@WRITTEN 0x0043b530 Flyer::resolveCollisionSurface
bool Flyer::resolveCollisionSurface( const Point3F *point, const Point3F *normal, MovementInfo *info )
{
   float overlap, distance;
   SSFlyerCollisionBasis axis0, axis1, axis2;
   info->collision->getRow( 0, &axis0.direction );
   info->collision->getRow( 1, &axis1.direction );
   info->collision->getRow( 2, &axis2.direction );

   Point3F adjustedNormal, adjustedPoint;
   if( destroyedEntries != 0 && m_dot( axis2.direction, *normal ) > 0.2f )
   {
      RMat3F &rot = *info->collision;
      RMat3F inverse;
      inverse = rot;
      inverse.inverse();
      Point3F body;
      m_mul( *normal, inverse, &adjustedNormal );
      m_mul( adjustedNormal, bodyOrientation, &body );
      m_mul( body, rot, &adjustedNormal );
      adjustedPoint = *point;
      adjustedPoint.x -= bodyHeightScale * normal->x;
      adjustedPoint.y -= bodyHeightScale * normal->y;
      adjustedPoint.z -= bodyHeightScale * normal->z;
   }
   else
   {
      adjustedNormal = *normal;
      adjustedPoint = *point;
   }

   axis0.signedProjection = m_dot( adjustedNormal, axis0.direction );
   axis0.absoluteProjection = (float) fabs( axis0.signedProjection );
   axis1.signedProjection = m_dot( adjustedNormal, axis1.direction );
   axis1.absoluteProjection = (float) fabs( axis1.signedProjection );
   axis2.signedProjection = m_dot( adjustedNormal, axis2.direction );
   axis2.absoluteProjection = (float) fabs( axis2.signedProjection );

   distance = (float) fabs( m_dot( adjustedNormal, info->collision->p - adjustedPoint ) );
   overlap = axis0.absoluteProjection * halfExtents.x
                       + axis1.absoluteProjection * halfExtents.y
                       + axis2.absoluteProjection * halfExtents.z - distance;
   if( !( overlap >= 0.0f ) )
      return false;

   axis0.extent = halfExtents.x; axis0.axisIndex = 0;
   axis1.extent = halfExtents.y; axis1.axisIndex = 1;
   axis2.extent = halfExtents.z; axis2.axisIndex = 2;
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      orientationGate = true;
   SSFlyerCollisionBasis *a = &axis0, *b = &axis1, *c = &axis2;
   flyerSortCollisionBasis( &a, &b, &c );
   if( !c->flyerBuildCollisionBasis( &adjustedNormal, info->collision, overlap, distance ) )
      return false;

   const float normalSpeed = m_dot( *normal, lVelocity );
   contact = true;
   if( SimGame::get()->getManager( SimGame::SERVER ) == manager )
      postCollisionAreaEffect( point, normalSpeed, axis2.signedProjection );
   if( !( axis2.signedProjection >= 0.0f ) )
      return true;
   if( !( normalSpeed >= 0.0f ) )
   {
      Point3F normalVelocity = *normal;
      normalVelocity *= normalSpeed;
      lVelocity -= normalVelocity;
      const float frictionLimit = -coefficient.friction * normalSpeed;
      Point3F tangent = lVelocity;
      const float tangentLength = tangent.len();
      if( tangentLength > frictionLimit )
         tangent *= frictionLimit / tangentLength;
      lVelocity -= tangent;
      normalVelocity *= coefficient.elasticity;
      lVelocity -= normalVelocity;
      aVelocity.set();
   }
   return true;
}

// The receiver owns the message and radius effect.  The two float parameters follow the
// original left-to-right stack order: speed first, then alignment.
//@WRITTEN 0x0043bd7c Flyer::postCollisionAreaEffect
void Flyer::postCollisionAreaEffect( const Point3F *point, float normalSpeed, float normalAlignment )
{
   if( !( normalAlignment >= 0.0f ) || ( nav.state == 2 && nav.cmdMode == 2 ) )
   {
      SimMessageEvent::post( this, SS_FLYER_COLLISION_MESSAGE );
   }
   else
   {
      const float threshold = normalAlignment * 15.0f + ( 1.0f - normalAlignment ) * 0.0f;
      const float scale = normalAlignment * 1.5f + ( 1.0f - normalAlignment ) * 10.0f;
      normalSpeed = -normalSpeed - threshold;
      if( normalSpeed > 0.0f )
      {
         const float strength = normalSpeed * coefficient.mass * scale;
         const float radius = esShapeInstance ? esShapeInstance->getShape().fRadius : 3.0f;
         applyAreaEffect( &point->x, getId(), radius, strength );
      }
      if( nav.enabled && nav.state == 6 && nav.phase == NavPhaseAligned )
         nav.phase = NavPhaseTurning;
   }
}

//@WRITTEN 0x0043beec Flyer::respondToImpact
void Flyer::respondToImpact( Int32 code )
{
   Vehicle::respondToImpact( code );
}

// After the two members, as in the image.
//@WRITTEN 0x0043bef4 flyerAbsOfLargerMagnitude
float flyerAbsOfLargerMagnitude( float first, float second )
{
   return first * first > second * second ? fabs( first ) : fabs( second );
}

// The Flyer's twin of the Herc's initHercCollisionAndPhysics, called from spawnIntoWorld.  The
// shape instance's first node's first object's box, re-centred in z, becomes the shape's bounds
// (shared by every flyer of the model); the instance's root delta transform is reset to the
// identity and the half extents go to halfExtents.
//@WRITTEN 0x0043bf34 Flyer::initVehicleCollisionBox
void Flyer::initVehicleCollisionBox()
{
   float mid;
   float radius;
   Box3F box;

   esShapeInstance->getNode( 0 )->fObjectList[ 0 ]->getBox( esShapeInstance, box );

   mid = ( box.fMin.z + box.fMax.z ) * 0.5f;
   box.fMin.z -= mid;
   box.fMax.z -= mid;

   SSFlInstanceAccess::shape( esShapeInstance )->fBounds = box;

   esShapeInstance->fRootDeltaTransform.identity();

   halfExtents.x = ( box.fMax.x - box.fMin.x ) * 0.5f;
   halfExtents.y = ( box.fMax.y - box.fMin.y ) * 0.5f;
   halfExtents.z = ( box.fMax.z - box.fMin.z ) * 0.5f;

   {
      TS::ShapeInstance *inst = esShapeInstance;
      radius = SSFlInstanceAccess::shape( inst )->fRadius;
      collisionImage.createCollisionImages(
         inst, SimGame::get()->getManager( SimGame::SERVER ) == manager,
         Point3F( 0.0f, 0.0f, 0.0f ), radius );
   }

   boundingBox.fMin = -halfExtents;
   boundingBox.fMax = halfExtents;

   movementFlags |= RotateBoundingBox;
   movementFlags |= UseFriction;
   movementFlags |= UseElasticity;
   movementFlags |= UseAngulerVelocity;
   movementFlags |= UseDrag;
   orientationGate = 0;
   coefficient.drag = 1.0f;
   coefficient.elasticity = 0.35f;
   coefficient.friction = 0.65f;

   if( isGhost() )
      collisionMask = 0;
   else
   {
      collisionMask = 0x3a16;
      forceMask |= SimMovementGravityForce;
   }

   setMass( definition()->mass );

   {
      SimContainer *root = 0;
      root = findObject( manager, 7, root );
      root->addObject( this );
   }
}

//@WRITTEN 0x0043c1b4 Flyer::initializeDamageRegions
void Flyer::initializeDamageRegions()
{
   buildDamageRegionNodeTables( SS_FLYER_REGION_FIRST, SS_FLYER_REGION_LAST,
                                SS_FLYER_EXCLUDED_DETAIL_COUNT );

   // The thirteen sheddable regions, cleared one by one; the table and the window start are reloaded for each store, as in the original.
   vitalRegions[ 0x2a - firstDamageRegion ] = false;
   vitalRegions[ 0x2c - firstDamageRegion ] = false;
   vitalRegions[ 0x2b - firstDamageRegion ] = false;
   vitalRegions[ 0x2d - firstDamageRegion ] = false;
   vitalRegions[ 0x26 - firstDamageRegion ] = false;
   vitalRegions[ 0x28 - firstDamageRegion ] = false;
   vitalRegions[ 0x27 - firstDamageRegion ] = false;
   vitalRegions[ 0x29 - firstDamageRegion ] = false;
   vitalRegions[ 0x2e - firstDamageRegion ] = false;
   vitalRegions[ 0x30 - firstDamageRegion ] = false;
   vitalRegions[ 0x2f - firstDamageRegion ] = false;
   vitalRegions[ 0x31 - firstDamageRegion ] = false;
   vitalRegions[ 0x32 - firstDamageRegion ] = false;

   regionSoundIds = &g_ssFlRegionScratch;
   // Vector::empty(), inlined, as in Tank and Herc
   if( g_ssFlRegionScratch.empty() )
      for( Int32 i = 0; i < damageRegionCount; i++ )
         g_ssFlRegionScratch.push_back( 0 );
}

// Maps the region code 0, 1 or 2 to the Vehicle's own region codes and hands it to the Vehicle's
// version, which takes any other code unchanged.
//@WRITTEN 0x0043c35c Flyer::getRegionPoint
void Flyer::getRegionPoint( Int32 code, Point3F *out )
{
   switch( code )
   {
      case SS_AI_AIM_BODY:
         code = -38;
         break;
      case SS_AI_AIM_LEFT_BODY:
         code = -39;
         break;
      case SS_AI_AIM_RIGHT_BODY:
         code = -41;
         break;
   }
   Vehicle::getRegionPoint( code, out );
}

// The transform, raised to the collision sphere's centre height.  Nothing in the image calls it.
//@WRITTEN 0x0043c384 Flyer::answerObjectTransformQuery
bool Flyer::answerObjectTransformQuery( SimObjectTransformQuery *query )
{
   query->tmat = publishedTransform;
   query->tmat.p.z += definition()->collisionCenter.z;
   return true;
}

//@WRITTEN 0x0043c3ac Flyer::answerTransformAndVelocityQuery
bool Flyer::answerTransformAndVelocityQuery( SimQuery *q )
{
   copyTransformAndVelocityToRecord( (SSMountNodeQuery *) q );
   return true;
}

// The force is copied aside; a force of type 1 is scaled by 2.5; then the base takes it and its
// answer is returned.
//@WRITTEN 0x0043c3b4 Flyer::addForce
bool Flyer::addForce( int ftype, const Point3F &vector, bool ignoreMass )
{
   Point3F force = vector;
   if( ftype == 1 )
      force *= 2.5f;
   return SimMovement::addForce( ftype, force, ignoreMass );
}
