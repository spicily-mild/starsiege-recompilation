//
// ssDamageState.cpp -- three functions off the destruction chain.
//
// Every non-obvious line carries the original address it was read from.
//
// Ungated.  Nothing here has been linked, deployed or run.
#include <ssSubsystemQueries.h>
#include <grdFile.h>
#include <esfObjectTypes.h>
#include <shapeGroupRep.h>
#include <staticBase.h>
#include <ssHercQuery.h>



//@WRITTEN 0x00450cbc ShapeGroupRep::ShapeGroupRep
ShapeGroupRep::ShapeGroupRep()
{
   type.set( SSShapeGroupObjectType );
}

// The destructor is the compiler's: it does not store the vtable first.

// The base onAdd, then the bounding box, then into the root container.
//@WRITTEN 0x00450cd8 ShapeGroupRep::onAdd
bool ShapeGroupRep::onAdd()
{
   if( Parent::onAdd() )
   {
      refreshBoundingBox();
      SimContainer *root = 0;
      root = findObject( manager, SimRootContainerId, root );
      root->addObject( this );
      return true;
   }
   else
      return false;
}

// Two queries go to the priority child (false with none); anything else goes to the base.
//@WRITTEN 0x00450d10 ShapeGroupRep::processQuery
bool ShapeGroupRep::processQuery( SimQuery *q )
{
   switch( q->type )
   {
      case SS_QUERY_OBJECT_TRANSFORM:
      case SS_QUERY_VEHICLE_STATE:
      {
         SimObject *child = (SimObject *) findHighestPriorityChild();
         if( child )
            return child->processQuery( q );
         break;
      }
      default:
         return Parent::processQuery( q );
   }
   return false;
}

// The bounding box is the priority child's, with the bounding-box type bit set; with no child the
// bit is cleared and the box is zeroed.
//@WRITTEN 0x00450d48 ShapeGroupRep::refreshBoundingBox
void ShapeGroupRep::refreshBoundingBox()
{
   SimContainer *child = (SimContainer *) findHighestPriorityChild();
   if( child )
   {
      type.set( SSDamageableObjectType );
      setBoundingBox( child->getBoundingBox() );
   }
   else
   {
      type.clear( SSDamageableObjectType );
      Box3F empty;
      empty.fMin.set( 0.0f, 0.0f, 0.0f );
      empty.fMax.set( 0.0f, 0.0f, 0.0f );
      setBoundingBox( empty );
   }
}

//@WRITTEN 0x00450da4 ShapeGroupRep::_addObject
void ShapeGroupRep::_addObject( SimObject *o )
{
   Parent::_addObject( o );
   refreshBoundingBox();
}

//@WRITTEN 0x00450db8 ShapeGroupRep::_removeObject
void ShapeGroupRep::_removeObject( SimObject *o )
{
   Parent::_addObject( o );
   refreshBoundingBox();
}

// The first child with the highest priority wins, not the last; destroyed children are skipped,
// and a child whose priority is -1 or lower is never chosen.
//@WRITTEN 0x00450dcc ShapeGroupRep::findHighestPriorityChild
SimShape *ShapeGroupRep::findHighestPriorityChild()
{
   StaticShape *best         = 0;
   Int32        bestPriority = -1;
   for( int i = 0; i < m_objectList.size(); i++ )
   {
      StaticShape *c = (StaticShape *) m_objectList[ i ];
      if( !c->getIsDestroyed() && bestPriority < c->m_replicatedValue )
      {
         bestPriority = c->m_replicatedValue;
         best         = c;
      }
   }
   return best;
}

IMPLEMENT_PERSISTENT_TAGS( ShapeGroupRep, FOURCC('S','G','R','E'), 0x108 );

//@WRITTEN 0x00450e1c ShapeGroupRep::read
Persistent::Base::Error ShapeGroupRep::read( StreamIO &s, int version, int user )
{
   return Parent::read( s, version, user );
}

//@WRITTEN 0x00450e40 ShapeGroupRep::write
Persistent::Base::Error ShapeGroupRep::write( StreamIO &s, int version, int user )
{
   return Parent::write( s, version, user );
}

//=================================================================================================
// The Vehicle destruction bodies below use the native Vehicle owner.  The decision
// models above remain for suites that drive them with byte-base test inputs.
//=================================================================================================
#include <simGame.h>










//=================================================================================================
