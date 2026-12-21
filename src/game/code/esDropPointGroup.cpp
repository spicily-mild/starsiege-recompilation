//
// esDropPointGroup.cpp -- ESDropPointGroup, recovered from Starsiege.exe (factory).
// See inc/esDropPointGroup.h for the layout and why there are no read/write overrides.
//
// Without this the loader reports `tag=ESDP UNREGISTERED` five times for
// Multiplayer/ctf_balance_of_power.mis.
//
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>

#include <simTerrain.h>
#include <simAction.h>
#include <esDropPointGroup.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>



static inline Point2F groundPoint( const Point3F &p )
{
   Point2F r( p.x, p.y );
   return r;
}

// Picks a drop point out of `set`, walking from the start index until a candidate has nothing
// standing on it (a line-of-sight sweep through the terrain container), and delivers the
// candidate's transform to the vehicle as a SimObjectTransformEvent through processEvent.  Returns
// false only for an empty set; when the walk wraps all the way round it takes the last candidate
// anyway.  A group (ESDropPointGroup) walks from its persistent cursor, which advances; a plain set
// starts at GetTickCount() % size.  The occupancy test casts a ray from 200 above the candidate to
// 100 below it through the root container.
//@WRITTEN 0x0048cdd4 Vehicle::chooseUnoccupiedDropPoint
bool Vehicle::chooseUnoccupiedDropPoint( SimSet *set, SimManager *manager )
{
   if( set->size() == 0 )
      return false;

   Int32 start;
   ESDropPointGroup *group = dynamic_cast<ESDropPointGroup *>( set );
   if( group )
   {
      start = group->dropPointCursor;
      if( group->size() <= start )
         start = 0;
      group->dropPointCursor = ( group->dropPointCursor + 1 ) % group->size();
   }
   else
      start = (UInt32) GetTickCount() % (UInt32) set->size();

   float lo = vehicleDefinition->collisionCenter[ 2 ];
   float hi = lo;
   lo -= vehicleDefinition->collisionRadius;
   hi += vehicleDefinition->collisionRadius;

   SimContainer *root = static_cast< SimContainer * >( manager->findObject( SimRootContainerId ) );
   SimTerrain *terrain = static_cast< SimTerrain * >( manager->findObject( SimTerrainId ) );

   TMat3F tmat;
   tmat.identity();

   Int32 i = start;
   for( ;; )
   {
      SimObject *dropPoint = (*set)[ i ];
      SimObjectTransformQuery q;
      if( dropPoint->processQuery( &q ) )
         ;

      if( terrain )
      {
         CollisionSurface surface;
         if( terrain->getSurfaceInfo( groundPoint( q.tmat.p ), &surface ) )
         {
            float terrainZ = surface.position.z;
            float z = q.tmat.p.z;
            if( z + hi > terrainZ && !( z + lo >= terrainZ ) )
               q.tmat.p.z = terrainZ - lo + SSDropPointSnapEps;
         }
      }

      SimContainerQuery query;
      query.box.fMin = q.tmat.p;
      query.box.fMin.z += SSDropPointBoxAbove;
      query.box.fMax = q.tmat.p;
      query.box.fMax.z -= SSDropPointBoxBelow;
      query.id = 0;
      query.mask = SSDropPointOccupancyMask;

      SimCollisionInfo info;
      if( root->findLOS( query, &info, SimCollisionImageQuery::Normal ) )
      {
         i = ( i + 1 ) % set->size();
         if( i == start )
         {
            tmat = q.tmat;
            break;
         }
      }
      else
      {
         tmat = q.tmat;
         break;
      }
   }

   SimObjectTransformEvent event( tmat );
   processEvent( &event );
   return true;
}


//---------------------------------------------------------------------------------------------
// The persistent registration.
//
//@WRITTEN 0x0048d168 ESDropPointGroup::getClass
IMPLEMENT_PERSISTENT_TAG( ESDropPointGroup, FOURCC( 'E', 'S', 'D', 'P' ) );

//@ 0x0048d170
Persistent::Base::Error ESDropPointGroup::read( StreamIO &sio, int version, int user )
{
   return Parent::read( sio, version, user );
}

//@ 0x0048d194
Persistent::Base::Error ESDropPointGroup::write( StreamIO &sio, int version, int user )
{
   return Parent::write( sio, version, user );
}
