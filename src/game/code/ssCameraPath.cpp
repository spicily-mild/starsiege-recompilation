
#include <console.h>
#include <ssAngles.h>
#include <cameraEvents.h>
#include <simCameraPathRep.h>



//---------------------------------------------------------------------------------------------
// The match test, instruction-identical at all three sites and unrolled per axis.
//
// / / and the corresponding runs in the other two.  Each axis
// computes the difference, squares it, and compares the square with the pooled 1.0e-12f with a
// strict `<` -- so an unordered compare reads as NOT matched, and the whole test is an equality test
// with a positional tolerance of about 1e-6.
//---------------------------------------------------------------------------------------------
static inline bool coordNear( float a, float b )
{
   return IsEqual( a, b );
}

class SSPointMatch : public Point3F
{
public:
   int matches( const SimCameraWaypoint::Data *node ) const
   {
      return coordNear( x, node->position.x )
          && coordNear( y, node->position.y )
          && coordNear( z, node->position.z );
   }
};



IMPLEMENT_PERSISTENT_TAGS( SimCameraPathRep,   SS_CAMERA_PATH_REP_FOURCC,   SS_CAMERA_PATH_REP_PERS_TAG );
IMPLEMENT_PERSISTENT_TAGS( SimCameraWaypoint,  SS_CAMERA_WAYPOINT_FOURCC,   SS_CAMERA_WAYPOINT_PERS_TAG );
IMPLEMENT_PERSISTENT_TAGS( SimCameraPathGroup, SS_CAMERA_PATH_GROUP_FOURCC, SS_CAMERA_PATH_GROUP_PERS_TAG );


//---------------------------------------------------------------------------------------------
// SimMarker, the vtable, then the three fields.
//@WRITTEN 0x00492538 SimCameraWaypoint::SimCameraWaypoint
SimCameraWaypoint::SimCameraWaypoint()
{
   fov       = 0.6f;
   rate      = 20.0f;
   unreadWord = 0;
}


//---------------------------------------------------------------------------------------------
// The waypoint's owner is its group; when that is a camera path group the group tells its
// rep to rebuild.  Run after every change to a waypoint's place or fields.
//@WRITTEN 0x00492568 SimCameraWaypoint::registerOwnerNetClass
void SimCameraWaypoint::registerOwnerNetClass()
{
   SimCameraPathGroup *owner = dynamic_cast<SimCameraPathGroup *>( getGroup() );
   if( owner )
      owner->registerNetObjectClass();
}


// Two event types are the waypoint's own: the message event goes to onMessage and the transform
// event to the virtual that applies it; everything else is SimMarker's.
//@WRITTEN 0x0049259c SimCameraWaypoint::processEvent
bool SimCameraWaypoint::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimObjectTransformEventType:
         return onSimObjectTransformEvent( (const SimObjectTransformEvent *) event );
      case SimMessageEventType:
         return onMessage( (const SimMessageEvent *) event );
   }
   return Parent::processEvent( event );
}


//---------------------------------------------------------------------------------------------
// The marker's own handler places the waypoint; then the rep is told.
//@WRITTEN 0x004925c4 SimCameraWaypoint::onSimObjectTransformEvent
bool SimCameraWaypoint::onSimObjectTransformEvent( const SimObjectTransformEvent *event )
{
   Parent::onSimObjectTransformEvent( event );
   registerOwnerNetClass();
   return true;
}


//---------------------------------------------------------------------------------------------
// The two smooth-path messages (0x61b4a, 0x61b4b -- the server command smoothCameraPath
// sends the first).  The waypoint's direction along the path (the unit vector from the previous
// waypoint to the next, getDirection) becomes the middle row of its rotation, with a vector at right
// angles to it and the cross product of the two for the others; the waypoint is then moved onto
// that rotation (setPosition, forced) and the path told.  The two messages are mirror images:
//     ( ( dir.y, -dir.x, dir.z ),  dir,  that x dir )
//     ( dir,  ( -dir.y, dir.x, dir.z ),  dir x that )
// The rows are not orthonormal when dir.z is not zero: the first row is dir rotated about Z but
// keeping dir.z, so it is not at right angles to dir, and the cross product is not a unit vector.
// Original as is.  A waypoint on a climbing path is left with
// a sheared matrix until getData normalises it on the next rebuild.
// Any other message is the marker's.
//@WRITTEN 0x004925dc SimCameraWaypoint::onMessage
bool SimCameraWaypoint::onMessage( const SimMessageEvent *event )
{
   if( event->message == IDITG_TANGENT || event->message == IDITG_NORMAL )
   {
      Point3F dir, a, b;

      if( !getDirection( &dir ) )
         return true;

      TMat3F t = transform;

      if( event->message == IDITG_TANGENT )
      {
         a.set( dir.y, -dir.x, dir.z );
         m_cross( a, dir, &b );
         t.m[ 0 ][ 0 ] = a.x;   t.m[ 0 ][ 1 ] = a.y;   t.m[ 0 ][ 2 ] = a.z;
         t.m[ 1 ][ 0 ] = dir.x; t.m[ 1 ][ 1 ] = dir.y; t.m[ 1 ][ 2 ] = dir.z;
         t.m[ 2 ][ 0 ] = b.x;   t.m[ 2 ][ 1 ] = b.y;   t.m[ 2 ][ 2 ] = b.z;
      }
      else
      {
         a.set( -dir.y, dir.x, dir.z );
         m_cross( dir, a, &b );
         t.m[ 0 ][ 0 ] = dir.x; t.m[ 0 ][ 1 ] = dir.y; t.m[ 0 ][ 2 ] = dir.z;
         t.m[ 1 ][ 0 ] = a.x;   t.m[ 1 ][ 1 ] = a.y;   t.m[ 1 ][ 2 ] = a.z;
         t.m[ 2 ][ 0 ] = b.x;   t.m[ 2 ][ 1 ] = b.y;   t.m[ 2 ][ 2 ] = b.z;
      }

      setPosition( t, 0, true );
      setMaskBits( 1 );
      registerOwnerNetClass();
   }
   else
      return Parent::processEvent( event );
   return true;
}


//---------------------------------------------------------------------------------------------
// The unit vector from the waypoint before this one on the path to the one after it.
// The group is cast to the path group, its first member that is a SimCameraPathRep is the path, and the
// two neighbours are the cursor routines' for THIS waypoint's
// place.  False when there is no group or no rep.
//@WRITTEN 0x004927e8 SimCameraWaypoint::getDirection
bool SimCameraWaypoint::getDirection( Point3F *out )
{
   SimCameraPathGroup *owner = dynamic_cast<SimCameraPathGroup *>( getGroup() );
   if( !owner )
      return false;

   SimCameraPathRep *rep = 0;
   for( SimSet::iterator it = owner->begin(); it != owner->end() && !rep; ++it )
      rep = dynamic_cast<SimCameraPathRep *>( *it );
   if( !rep )
      return false;

   Data here;
   getData( &here );
   const float *before = (const float *) rep->getPreviousPathNode( &here.position );
   const float *after  = (const float *) rep->getNextPathNode( &here.position );

   out->x = ( -before[ 0 ] + after[ 0 ] ) * 0.5f;
   out->y = ( -before[ 1 ] + after[ 1 ] ) * 0.5f;
   out->z = ( -before[ 2 ] + after[ 2 ] ) * 0.5f;
   out->normalize( 1.0f );
   return true;
}


//---------------------------------------------------------------------------------------------
// The waypoint as the path's Data record: the transform's rotation orthonormalised (the
// three columns re-made by cross products, then unit length, the scale flag cleared) turned into a
// quaternion, the position, and the two fields.  RMat3F::normalize is that sequence.
//@WRITTEN 0x00492914 SimCameraWaypoint::getData
void SimCameraWaypoint::getData( Data *out )
{
   TMat3F t = transform;
   t.normalize();
   out->orientation.set( t );
   out->position = t.p;
   out->fov  = fov;
   out->rate = rate;
}


//---------------------------------------------------------------------------------------------
// The reverse: the two fields, then a transform from the record's quaternion
// (makeMatrix, flagged as holding a rotation) and position, forced into place, and the path told.
//@WRITTEN 0x00492afc SimCameraWaypoint::setData
void SimCameraWaypoint::setData( const Data *data )
{
   fov  = data->fov;
   rate = data->rate;

   TMat3F t( data->orientation, data->position );

   setPosition( t, 0, true );
   registerOwnerNetClass();
}


//---------------------------------------------------------------------------------------------
// The editor hands the fields back: the marker's, then the field of view and the rate
// and the two action buttons' records (read into locals and dropped), the field of view held to
// 10..170 and scaled by pi/180, the rate held at 1e-6 or more, and the rep told.
// The editor round trip doubles the field of view.  inspectWrite shows degrees as
// fov * 360 / pi (the field is a half angle in radians); this reads them back as degrees * pi / 180
// with no halving, so every pass through the dialog doubles the stored angle.
//@WRITTEN 0x00492b84 SimCameraWaypoint::inspectRead
void SimCameraWaypoint::inspectRead( Inspect *inspect )
{
   Parent::inspectRead( inspect );
   inspect->read( IDITG_FOV, fov );
   inspect->read( IDITG_VELOCITY, rate );
   inspect->readActionButton( IDITG_TANGENT, 0, 0 );
   inspect->readActionButton( IDITG_NORMAL, 0, 0 );

   fov = max( min( fov, 170.0f ), 10.0f );
   fov = fov * M_PI * ( 1.0 / 360.0 );
   rate = max( 1.0e-6f, rate );
   registerOwnerNetClass();
}


//---------------------------------------------------------------------------------------------
// The marker's fields, the field of view as degrees (fov * 360 / pi), the rate, and the two
// action buttons, each addressed to the waypoint with its own id as the message.
//@WRITTEN 0x00492c98 SimCameraWaypoint::inspectWrite
void SimCameraWaypoint::inspectWrite( Inspect *inspect )
{
   Parent::inspectWrite( inspect );
   RealF degrees = fov * 360.0f * ( 1.0 / M_PI );
   inspect->write( IDITG_FOV, degrees );
   inspect->write( IDITG_VELOCITY, rate );
   inspect->writeActionButton( IDITG_TANGENT, this, IDITG_TANGENT );
   inspect->writeActionButton( IDITG_NORMAL, this, IDITG_NORMAL );
}


//---------------------------------------------------------------------------------------------
// The marker's record, then the Data record whole (0x24 bytes), applied (setData), and the
// stream's status.
//@WRITTEN 0x00492d60 SimCameraWaypoint::read
Persistent::Base::Error SimCameraWaypoint::read( StreamIO &sio, int version, int user )
{
   Error error = Parent::read( sio, version, user );
   if( error != Ok )
      return error;

   Data record;
   sio.read( sizeof( Data ), &record );
   setData( &record );
   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}


//---------------------------------------------------------------------------------------------
//@WRITTEN 0x00492db8 SimCameraWaypoint::write
Persistent::Base::Error SimCameraWaypoint::write( StreamIO &sio, int version, int user )
{
   Error error = Parent::write( sio, version, user );
   if( error != Ok )
      return error;

   Data record;
   getData( &record );
   sio.write( sizeof( Data ), &record );
   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}


//---------------------------------------------------------------------------------------------
// SimContainer, the vtable, the waypoint vector,
// the two net flags (ScopeAlways 0x40, Ghostable 0x100), the name.
//@WRITTEN 0x00492e10 SimCameraPathRep::SimCameraPathRep
SimCameraPathRep::SimCameraPathRep()
 : waypoints( 5 )
{
   netFlags.set( ScopeAlways );
   netFlags.set( Ghostable );
   pathName = 0;
}


//---------------------------------------------------------------------------------------------
// The name's buffer, then the vector, then SimContainer.
//@WRITTEN 0x00492e48 SimCameraPathRep::~SimCameraPathRep
SimCameraPathRep::~SimCameraPathRep()
{
   delete [] pathName;
}


// The cursor is advanced and wrapped before the loop breaks on a match.  That is why the function
// is "next": a match on element k returns element k+1, and a match on the last element returns the
// first.  It is also the only place the two loop exits differ, and reordering them turns the
// function into a plain search.
//@WRITTEN 0x00492e90 SimCameraPathRep::getNextPathNode
SimCameraWaypoint::Data *SimCameraPathRep::getNextPathNode( const Point3F *p )
{
   Int32 n = waypoints.size();

   if( n == 0 )
      return 0;

   if( p == 0 )
      return waypoints.begin();

   SimCameraWaypoint::Data *cur = waypoints.begin();

   for( ; n; --n )
   {
      bool matched = ( (const SSPointMatch *) p )->matches( cur );

      cur++;
      if( cur == waypoints.end() )
         cur = waypoints.begin();

      if( matched )
         break;
   }

   if( n == 0 )
      return waypoints.begin();

   return cur;
}


// getNextPathNode with the cursor moving backward: the wrap is tested before the step instead of
// after it, and the wrap target is the last element.
//@WRITTEN 0x00492fd0 SimCameraPathRep::getPreviousPathNode
SimCameraWaypoint::Data *SimCameraPathRep::getPreviousPathNode( const Point3F *p )
{
   Int32 n = waypoints.size();

   if( n == 0 )
      return 0;

   if( p == 0 )
      return waypoints.begin();

   SimCameraWaypoint::Data *cur = waypoints.begin();

   for( ; n; --n )
   {
      bool matched = ( (const SSPointMatch *) p )->matches( cur );

      if( cur == waypoints.begin() )
         cur = waypoints.end() - 1;
      else
         cur--;

      if( matched )
         break;
   }

   if( n == 0 )
      return waypoints.begin();

   return cur;
}


// The same backward walk as getPreviousPathNode, with the cursor turned into an index at the end
// (a signed divide of a byte difference; keep it signed).  One early exit differs, which is why
// the two are not one function: a zero count or a null `p` returns 0 past the divide, where
// getPreviousPathNode returns the first waypoint.
//@WRITTEN 0x00493104 SimCameraPathRep::findPathNodeNearestPoint
Int32 SimCameraPathRep::findPathNodeNearestPoint( const Point3F *p )
{
   Int32 n = waypoints.size();

   if( n == 0 || p == 0 )
      return 0;

   SimCameraWaypoint::Data *cur = waypoints.begin();

   for( ; n; --n )
   {
      bool matched = ( (const SSPointMatch *) p )->matches( cur );

      if( cur == waypoints.begin() )
         cur = waypoints.end() - 1;
      else
         cur--;

      if( matched )
         break;
   }

   if( n == 0 )
      cur = waypoints.begin();

   return cur - waypoints.begin();
}



//---------------------------------------------------------------------------------------------
// The heap copy of a name the rep keeps:
// new char[ strlen + 1 ] and the bytes, null for null.
static inline char *copyName( const char *name )
{
   if( !name )
      return 0;
   return strcpy( new char[ strlen( name ) + 1 ], name );
}


//---------------------------------------------------------------------------------------------
// SimObject's; a rep that already has a name has it assigned (so the group's
// dictionary knows it); then the waypoint list is built.
//@WRITTEN 0x00493238 SimCameraPathRep::onGroupAdd
void SimCameraPathRep::onGroupAdd()
{
   Parent::onGroupAdd();
   if( pathName )
      assignName( pathName );
   rebuildGroupMemberList();
}


//---------------------------------------------------------------------------------------------
// Server ONLY (a ghost, netFlags bit 1, keeps the list it was sent): the list is emptied
// and every SimCameraWaypoint in the group (the rep's own group, cast to the path group) appends its
// Data record (getData, the last element); mask bit 2 says the list changed.
//@WRITTEN 0x00493260 SimCameraPathRep::rebuildGroupMemberList
void SimCameraPathRep::rebuildGroupMemberList()
{
   SimCameraPathGroup *owner;
   SimSet::iterator    it;
   SimCameraWaypoint  *waypoint;

   if( isGhost() == false )
   {
      waypoints.clear();
      owner = dynamic_cast<SimCameraPathGroup *>( getGroup() );
      if( owner )
      {
         for( it = owner->begin(); it != owner->end(); ++it )
         {
            waypoint = dynamic_cast<SimCameraWaypoint *>( *it );
            if( waypoint )
            {
               waypoints.increment();
               waypoint->getData( &waypoints.last() );
            }
         }
      }
      setMaskBits( NetMaskWaypoints );
   }
}


//---------------------------------------------------------------------------------------------
// The name the object is given is copied (the old copy is not freed, as in the original)
// and mask bit 1 sends it.
//@WRITTEN 0x0049333c SimCameraPathRep::onNameChange
void SimCameraPathRep::onNameChange( const char *name )
{
   pathName = copyName( name );
   setMaskBits( NetMaskName );
}


//---------------------------------------------------------------------------------------------
// The spline camera's span event (0x473) is answered by the script hook; everything else is
// the base's.
//@WRITTEN 0x00493398 SimCameraPathRep::processEvent
bool SimCameraPathRep::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SplineUpdateEventType:
         return createCameraWaypoint( (const SplineUpdateEvent *) event );
   }
   return Parent::processEvent( event );
}


//---------------------------------------------------------------------------------------------
// Server ONLY: the
// camera reached waypoint N (the event's index + 1) and the script is told.  The function run is
// "<pathName>::camera::waypoint<N>" if that exists (the rep's name, "::", then the base name), else
// "camera::waypoint<N>"; it is called with the rep's id as a string.  True when there was nothing to
// run; otherwise whether the script returned a non-empty string.
// The two names are built in 256-byte frames and the path name is copied unchecked: a name over
// about 230 characters overruns the frame (original).
//@WRITTEN 0x004933b0 SimCameraPathRep::createCameraWaypoint
bool SimCameraPathRep::createCameraWaypoint( const SplineUpdateEvent *event )
{
   if( !manager->isServer() )
      return true;

   char        idText[ 8 ];
   char        full[ 256 ];
   char        base[ 256 ];
   const char *function = 0;

   sprintf( base, "camera::waypoint%d", event->node );
   if( pathName )
   {
      strcpy( full, pathName );
      strcat( full, "::" );
      strcat( full, base );
      if( Console->isFunction( full ) )
         function = full;
   }
   if( !function )
      if( Console->isFunction( base ) )
         function = base;
   if( function )
   {
      itoa( id, idText, 10 );
      return Console->executef( 2, function, idText ) != 0;
   }
   return true;
}


//---------------------------------------------------------------------------------------------
// The ghost's update.  The id always (32 bits); with mask bit 2 every waypoint, a flag and
// the 0x24-byte record, then a flag that closes the list; with mask bit 1 and a non-empty name, a flag and
// the name.  Returns 0 when the name went out, else the mask's bit 1 -- so a name that could not be
// sent (none yet) stays dirty.
//@WRITTEN 0x004934b8 SimCameraPathRep::packUpdate
DWORD SimCameraPathRep::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   stream->writeInt( id, 0x20 );
   if( mask & NetMaskWaypoints )
   {
      for( SimCameraWaypoint::Data *p = waypoints.begin(); p != waypoints.end(); p++ )
      {
         stream->writeFlag( true );
         stream->write( sizeof( SimCameraWaypoint::Data ), p );
      }
   }
   stream->writeFlag( false );

   if( pathName && pathName[ 0 ] && ( mask & NetMaskName ) )
   {
      stream->writeFlag( true );
      stream->writeString( pathName );
      return 0;
   }
   stream->writeFlag( false );
   return mask & NetMaskName;
}


//---------------------------------------------------------------------------------------------
// The client's side: the list emptied, the server's id, the records until the closing flag,
// then, if the flag says so, the name -- assigned through the group when the rep is in one, else kept.
//@WRITTEN 0x00493570 SimCameraPathRep::unpackUpdate
void SimCameraPathRep::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   waypoints.clear();
   netId = stream->readInt( 0x20 );
   while( stream->readFlag() )
   {
      SimCameraWaypoint::Data record;
      stream->read( sizeof( SimCameraWaypoint::Data ), &record );
      waypoints.push_back( record );
   }
   if( stream->readFlag() )
   {
      char name[ 256 ];
      stream->readString( name );
      if( group )
         assignName( name );
      else
         pathName = copyName( name );
   }
}

// Slot 11/12: empty overrides.
//@ 0x004936c8
void SimCameraPathRep::inspectRead( Inspect * )
{
}

//@ 0x004936cc
void SimCameraPathRep::inspectWrite( Inspect * )
{
}

//---------------------------------------------------------------------------------------------
// SimNetObject's record, then four bytes read and dropped.
//@WRITTEN 0x004936d0 SimCameraPathRep::read
Persistent::Base::Error SimCameraPathRep::read( StreamIO &sio, int version, int user )
{
   Error error = Parent::read( sio, version, user );
   if( error != Ok )
      return error;

   Int32 unread;
   sio.read( sizeof( unread ), &unread );
   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}


//---------------------------------------------------------------------------------------------
// SimNetObject's record, then the four bytes 1.
//@WRITTEN 0x0049371c SimCameraPathRep::write
Persistent::Base::Error SimCameraPathRep::write( StreamIO &sio, int version, int user )
{
   Error error = Parent::write( sio, version, user );
   if( error != Ok )
      return error;

   Int32 one = 1;
   sio.write( one );
   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}


//@WRITTEN 0x00493770 SimCameraPathGroup::SimCameraPathGroup
SimCameraPathGroup::SimCameraPathGroup()
{
   setStable( true );
   path = 0;
}


//---------------------------------------------------------------------------------------------
// A SimCameraPathRep may join once: the first is kept as THE path, a second is refused with
// a task-modal error box and a null.  Anything
// else, and the first rep, is the group's; a waypoint joining tells the rep to rebuild.
//@WRITTEN 0x00493790 SimCameraPathGroup::addObject
SimObject *SimCameraPathGroup::addObject( SimObject *object )
{
   SimCameraPathRep *rep = dynamic_cast<SimCameraPathRep *>( object );
   if( rep )
   {
      if( path == 0 )
         path = rep;
      else
      {
         MessageBox( 0,
                     SimTagDictionary::getString( manager, IDSTR_CAMERA_PATH_REP ),
                     SimTagDictionary::getString( manager, IDSTR_ERROR ),
                     0x2010 );
         return 0;
      }
   }

   Parent::addObject( object );
   if( dynamic_cast<SimCameraWaypoint *>( object ) )
      registerNetObjectClass();
   return object;
}


//---------------------------------------------------------------------------------------------
// The rep leaving empties the slot; any other member leaving makes the rep rebuild (before the
// member is gone, so the rebuilt list still holds a waypoint that is on its way out, as in the original).
// Then the group's.
//@WRITTEN 0x0049382c SimCameraPathGroup::removeObject
void SimCameraPathGroup::removeObject( SimObject *object )
{
   if( object == path )
      path = 0;
   else if( path )
      path->rebuildGroupMemberList();

   Parent::removeObject( object );
}


//---------------------------------------------------------------------------------------------
// The rep, when there is one, rebuilds.
//@WRITTEN 0x00493858 SimCameraPathGroup::registerNetObjectClass
void SimCameraPathGroup::registerNetObjectClass()
{
   if( path )
      path->rebuildGroupMemberList();
}

// SimCameraWaypoint::getDefaultShape is inline in the class body.
