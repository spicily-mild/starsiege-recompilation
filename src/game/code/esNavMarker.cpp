//
// esNavMarker.cpp -- ESNavMarker, the navigation marker a mission file places: its construction,
// the marker set it joins, its see-through animated shape, ground alignment, team visibility,
// marker cycling and persistence.
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <esfObjectTypes.h>
#include <simTerrain.h>
#include <esNavMarker.h>
#include <herc.h>
#include <netGhostManager.h>
#include <FearPlayerPSC.h>
#include <ssHudManager.h>
#include <ssCampaignSquadState.h>
#include <ssTeamRelation.h>

// The format version write() stamps on a record, after the sentinel byte no version 1 record starts with.
static Int32 ESNavMarkerPersistVersion = 4;
enum { ESNavMarkerVersionSentinel = 0x63 };
// The mission editor is open: every marker draws as a finished, solid model (onSimEditEvent sets it).
static bool esNavMarkerEditorOpen = false;
// The one-slot order-marker mailbox: ESNavMarkerEvent::unpack fills it, the next spawned vehicle drains it.
Int32 ssOrderMarkerMailbox = -1;

// The constructor; the fields are set in the original order.
ESNavMarker::ESNavMarker()
{
   colorIndex = 0xf0;
   teamMask   = 0x0f;
   markerId   = -1;
   nameBuf[0] = 0;              // the first byte of the name buffer is zeroed

   nameString = 0;
   nameTag    = 0;
   groundAlignmentStale   = 1;
   displayable   = 1;
   lastAnimationTime   = 0;

   // SimMarker's own constructor leaves both flags unset, so they are set here.
   netFlags.set( ScopeAlways | Ghostable );
}

ESNavMarker::~ESNavMarker()
{
}

// The marker set every ESNavMarker joins in onAdd, found with findObject and no cast.
#define ESNavMarkerSetId    SimRangeNum( EsIdRange, 19 )   // 631 = 0x277

// SimMarker::onAdd first (false: nothing more). Then the marker takes its own object type and
// joins the marker set of its manager, creating that set (a stable, non-owning SimSet) the first
// time any marker is added. The marker's id (the key esMarkerIndexForId searches the set by) is 0
// for the first marker and one past the last member's id after that, so the set stays sorted
// ascending. The marker is made ghostable, then gets its shape: none on the server, the virtual
// shapeOn on a client.
//@WRITTEN 0x0048d4a8 ESNavMarker::onAdd
bool ESNavMarker::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   type = SSNavMarkerObjectType;
   SimSet *markerSet = static_cast<SimSet *>( manager->findObject( ESNavMarkerSetId ) );
   if( !markerSet )
   {
      markerSet = new SimSet( false );
      markerSet->setId( ESNavMarkerSetId );
      markerSet->setStable( true );
      manager->addObject( markerSet );
      markerId = 0;
   }
   else if( markerSet->size() )
      markerId = static_cast<ESNavMarker *>( (*markerSet)[ markerSet->size() - 1 ] )->markerId + 1;
   else
      markerId = 0;
   markerSet->addObject( this );
   ghostsOn();
   if( manager->isServer() )
      shapeOff();
   else
      shapeOn();
   return true;
}

// Calls SimMarker::onRemove and nothing else; the marker is not taken out of the set here, the
// set's own delete notification drops it.
//@WRITTEN 0x0048d584 ESNavMarker::onRemove
void ESNavMarker::onRemove()
{
   Parent::onRemove();
}

// Advances the shape's first thread by the time since the last step and sets its playback rate
// to 1.0 forward or -1.0 backward. The thread's rate is the Thread's time scale.
void ESNavMarker::advanceAnimation( bool forward )
{
   // The shape instance's first thread is fetched again for each use, with no null test. The
   // world time is the manager's.
   inst->getThread( 0 )->AdvanceTime( manager->getCurrentTime() - lastAnimationTime );
   inst->getThread( 0 )->setTimeScale( forward ? 1.0f : -1.0f );
   lastAnimationTime = manager->getCurrentTime();
}


// A virtual slot onAdd calls on a client. SimMarker::shapeOn loads and instances the shape; then
// the marker makes it a see-through one: the first material is flagged transparent, its bitmap
// gets the transparent attribute, the material's renderers are resolved again, the first thread
// is created and set to play backwards, and the image is sorted as a translucent one. Nothing is
// tested: a material with no texture map would write through a null bitmap.
//@WRITTEN 0x0048d600 ESNavMarker::shapeOn
void ESNavMarker::shapeOn()
{
   Parent::shapeOn();

   TS::Material &material = const_cast<TS::MaterialList &>( inst->getMaterialList() )[ 0 ];
   material.fParams.fFlags |= TS::Material::TextureTransparent;
   GFXBitmap *texture = const_cast<GFXBitmap *>( material.getTextureMap() );
   texture->attribute |= BMA_TRANSPARENT;
   material.resolveRender();

   inst->CreateThread();
   inst->getThread( 0 )->setTimeScale( -1.0f );
   image.itype = SimRenderImage::Translucent;
}

namespace
{
   // The hostility test, inline (ssVehicleModule.cpp has the same copy).
   inline bool tcRelation( UInt8 ownTeam, UInt8 otherTeam, bool wantHostile )
   {
      if( ownTeam == 0 || otherTeam == 0 )
         return false;
      return wantHostile ? ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) != 0 )   // unbounded, as in the original
                         : ( ( g_ssTeamHostility[ bitMaskToIndex( ownTeam ) ] & otherTeam ) == 0 );
   }
}

#define SS_MARKER_AT( set, i )   ( (ESNavMarker *) (*( set ))[ ( i ) ] )

// The thread's position against the start of the sequence, squared against 1e-4: the marker has
// not begun to animate in.
static inline bool navMarkerAtRest( RealF position )
{
   RealF distance = position - 0.0f;
   return distance * distance < 0.0001f;
}

// Builds the marker's render image every frame and does its animation step.
//   * Mission editor open: the marker is shown finished (thread forward at full rate, moved to
//     the end of the sequence) and the animation clock is stamped.
//   * Otherwise it draws only when displayable, its thread has left the start of the sequence,
//     and the HUD manager exists and is watching a vehicle.
//   * A stale ground alignment (set by every transform event) is rebuilt from a line traced
//     against the world container: the surface normal becomes the up axis (straight up when
//     nothing is hit), with right and forward completing the rows of groundAlignment.
//   * The rotation is that alignment spun about z by the world time; the thread is advanced and
//     the node transforms brought up to date.
//   * The image sorts by camera depth like every translucent object: near/depth, or 0.99 when
//     nearer than the near plane. SimMarker's handler then fills the query.
// The trace's SimContainerQuery id, type and detail are never written, so the excluded object id
// is stack garbage.
//@WRITTEN 0x0048d670 ESNavMarker::onSimRenderQueryImage
bool ESNavMarker::onSimRenderQueryImage( SimRenderQueryImage *query )
{
   if( esNavMarkerEditorOpen )
   {
      inst->getThread( 0 )->setTimeScale( 1.0f );
      inst->getThread( 0 )->AdvancePosition( 1.0f, true );
      lastAnimationTime = manager->getCurrentTime();
   }
   else
   {
      if( !displayable || navMarkerAtRest( inst->getThread( 0 )->getPosition() ) )
         return false;
      SimGui::HudManager *hud = dynamic_cast<SimGui::HudManager *>( manager->findObject( HudManagerId ) );
      if( !hud || !hud->m_watchedVehicle )
         return false;
   }

   if( groundAlignmentStale )
   {
      SimContainerQuery cq;                                          // id, type, detail left unset as in the original
      cq.box.fMin = cq.box.fMax = transform.p;
      cq.box.fMin.z -= 1.0f;
      cq.box.fMax.z += 10.0f;
      cq.mask = 6;
      SimContainer *root = 0;
      root = findObject( manager, SimRootContainerId, root );
      SimCollisionInfo info;
      Point3F right;
      Point3F forward;
      Point3F up;
      Point3F ahead;
      if( root->findLOS( cq, &info, SimCollisionImageQuery::High ) )
         m_mul( info.surfaces[ 0 ].normal, (const RMat3F &) info.surfaces.tWorld, &up );
      else
         up.set( 0.0f, 0.0f, 1.0f );
      ahead.set( 0.0f, 1.0f, 0.0f );
      m_cross( ahead, up, &right );
      right.normalize();
      m_cross( up, right, &forward );
      groundAlignment.setRow( 0, right );
      groundAlignment.setRow( 1, forward );
      groundAlignment.setRow( 2, up );
      groundAlignmentStale = 0;
   }

   TMat3F &placement = transform;
   RMat3F spin;
   EulerF( 0.0f, 0.0f, manager->getCurrentTime() * 1.0f ).makeMatrix( &spin );
   m_mul( spin, groundAlignment, &placement );

   inst->getThread( 0 )->AdvanceTime( manager->getCurrentTime() - lastAnimationTime );
   lastAnimationTime = manager->getCurrentTime();
   inst->animate();

   TSRenderContext *rc = query->renderContext;
   RealF nearDistance = rc->getCamera()->getNearDist();
   Point3F cameraPoint;
   m_mul( placement.p, rc->getCamera()->getTWC(), &cameraPoint );
   image.sortValue = cameraPoint.y <= nearDistance ? 0.99f : nearDistance / cameraPoint.y;
   return Parent::onSimRenderQueryImage( query );
}

// A transform event marks the ground alignment stale (the flag the constructor sets to 1 and
// unpackUpdate / inspectRead set again); everything then goes to SimMarker's handler.
//@WRITTEN 0x0048da64 ESNavMarker::processEvent
bool ESNavMarker::processEvent( const SimEvent *event )
{
   if( event->type == SimObjectTransformEventType )
      groundAlignmentStale = 1;
   return Parent::processEvent( event );
}

// The index of the marker with this id in the marker set, or -1. It is a downward linear scan
// from a hint (the id itself, clamped to the last index), so it relies on the set being sorted
// ascending by marker id and the ids being dense; on an unsorted set it misses present entries.
Int32 esMarkerIndexForId( Int32 markerId, SimSet *markerSet )
{
   if( !markerSet || markerId < 0 )
      return -1;

   Int32 i     = markerId;
   Int32 count = markerSet->size();

   if( count <= markerId )
      i = count - 1;

   // No lower-bound test, so an empty set makes i = -1 and reads set[-1]; a guard would be a
   // divergence. Every comparison re-reads set[ i ]->markerId (no copy is kept).
   if( ( (ESNavMarker *) (*markerSet)[ i ] )->markerId == markerId )
      return i;

   if( markerId < ( (ESNavMarker *) (*markerSet)[ i ] )->markerId )
   {
      while( --i >= 0 && markerId < ( (ESNavMarker *) (*markerSet)[ i ] )->markerId )
         ;

      if( i >= 0 && ( (ESNavMarker *) (*markerSet)[ i ] )->markerId == markerId )
         return i;

      return -1;
   }

   return -1;
}


// The marker with this id, or 0. The argument is an id (it goes through the id-to-index lookup),
// not an index. A hidden marker and a missing marker both return 0. The set is used without a
// dynamic cast: id 0x277 is trusted to be a set.
//@WRITTEN 0x0048db00 esFindVisibleMarkerById
ESNavMarker *esFindVisibleMarkerById( Int32 markerId, SimManager *manager )
{
   SimSet *markerSet = (SimSet *) manager->findObject( MarkerSetId );
   Int32 index = esMarkerIndexForId( markerId, markerSet );
   // A clear displayable flag means "do not report this one".
   if( index == -1 || !( (ESNavMarker *) (*markerSet)[ index ] )->displayable )
      return 0;
   ESNavMarker *marker = (ESNavMarker *) (*markerSet)[ index ];
   return marker;
}

//@ 0x0048db44
ESNavMarker *esFindMarkerByName( const char *name, SimManager *manager )
{
   SimSet *markerSet = (SimSet *) manager->findObject( MarkerSetId );
   if( !markerSet || !name )
      return 0;
   for( SimSet::iterator itr = markerSet->begin(); itr != markerSet->end(); itr++ )
   {
      ESNavMarker *marker = (ESNavMarker *) *itr;
      if( !strcmp( marker->getName(), name ) )
         return marker;
   }
   return 0;
}


// True when the marker is some other player's personal marker in a self-hostile team (a team at
// war with itself, as in deathmatch); both callers skip the marker when this answers true.
// Answers 0 on a loaded save game, a team that differs from the marker's, a team not hostile to
// itself, or no client control object; otherwise whether the control object's display name for
// the team differs from the marker's name after the "nav" prefix.
//@WRITTEN 0x0048dbb4 ESNavMarker::markerIsOthersPersonal
UInt8 ESNavMarker::markerIsOthersPersonal( UInt8 team, SimManager *manager )
{
   if( gCampaignRoster.saveGameLoaded || team != teamMask ||
       !tcRelation( team, team, true ) )
      return 0;

   PlayerPacketStreamClient *psc = (PlayerPacketStreamClient *) manager->findObject( PlayerPSCId );
   if( !psc )
      return 0;
   SimObject *ctl = psc->ssGetControlObject();
   if( !ctl )
      return 0;

   const char *prefix = SimTagDictionary::getString( manager, IDSTR_NAV );
   const UInt32 n = (UInt32) strlen( prefix ) + 1;
   const char *name = nameString;
   if( n > (UInt32) strlen( name ) )
      return 0;

   return (UInt8) ( strcmp( static_cast<Vehicle *>( ctl )->getDisplayName( (Int32) team ),
                            name + n ) != 0 );
}

// The next visible marker id after the current one for a team. No set gives 0, an empty set -1;
// the search starts one past the current marker (at 0 when the id is negative), tests the start
// itself first, steps with `(i + 1) % n`, and returns the current id when it comes back round to
// the start.
//@WRITTEN 0x0048dc94 findNextVisibleMarker
Int32 findNextVisibleMarker( Int32 current, UInt8 team, SimManager *manager )
{
   SimSet *set = (SimSet *) manager->findObject( MarkerSetId );
   if( !set )
      return 0;
   const Int32 n = set->size();
   if( n == 0 )
      return -1;

   Int32 i;
   if( current < 0 )
      i = 0;
   else
      i = ( esMarkerIndexForId( current, set ) + 1 ) % n;
   const Int32 start = i;

   // The three tests are the loop condition; the step and the wrap-around check are its body.
   while( ( SS_MARKER_AT( set, i )->teamMask & team ) == 0 ||
          !SS_MARKER_AT( set, i )->displayable ||
          SS_MARKER_AT( set, i )->markerIsOthersPersonal( team, manager ) )
   {
      i = ( i + 1 ) % n;
      if( i == start )
         return current;
   }
   return SS_MARKER_AT( set, i )->getMarkerId();
}

// The mirror: starts at `(index + n - 1) % n` (at n - 1 when the id is negative), steps with
// `(n + i - 1) % n`.
//@WRITTEN 0x0048dd60 findPrevVisibleMarker
Int32 findPrevVisibleMarker( Int32 current, UInt8 team, SimManager *manager )
{
   SimSet *set = (SimSet *) manager->findObject( MarkerSetId );
   if( !set )
      return 0;
   const Int32 n = set->size();
   if( n == 0 )
      return -1;

   Int32 i;
   if( current < 0 )
      i = n - 1;
   else
      i = ( esMarkerIndexForId( current, set ) + n - 1 ) % n;
   const Int32 start = i;

   // The three tests are the loop condition; the step and the wrap-around check are its body.
   while( ( SS_MARKER_AT( set, i )->teamMask & team ) == 0 ||
          !SS_MARKER_AT( set, i )->displayable ||
          SS_MARKER_AT( set, i )->markerIsOthersPersonal( team, manager ) )
   {
      i = ( i + n - 1 ) % n;
      if( i == start )
         return current;
   }
   return SS_MARKER_AT( set, i )->getMarkerId();
}

void ESNavMarker::setDisplayable( bool on )
{
   displayable = on;
   setMaskBits( 0xFFFFFFFF );
}

//@WRITTEN 0x0048de3c ESNavMarker::setName
void ESNavMarker::setName( const char *name )
{
   if( strlen( name ) < 0x50 )
      strcpy( nameBuf, name );
   else
   {
      Int32 i;
      for( i = 0; i < 0x4f; i++ )
         nameBuf[ i ] = name[ i ];
      nameBuf[ i ] = 0;
   }
   nameString = nameBuf;
   setMaskBits( 0xFFFFFFFF );
}


// setColorIndex, setTeamMask and setDisplayable each store their field and set every mask bit,
// so the next packUpdate resends the whole record instead of a delta.
//@WRITTEN 0x0048deb4 ESNavMarker::setColorIndex
void ESNavMarker::setColorIndex( UInt8 index )
{
   colorIndex = index;
   setMaskBits( 0xFFFFFFFF );
}

//@WRITTEN 0x0048dec4 ESNavMarker::setTeamMask
void ESNavMarker::setTeamMask( UInt8 mask )
{
   teamMask = mask;
   setMaskBits( 0xFFFFFFFF );
}

// Only the mission editor's event is handled; any other editor leaves the event unhandled.
// Opening the editor sets the global that makes every marker draw as a finished, solid model
// (onSimRenderQueryImage's first arm), makes the marker ghostable and puts its shape up through
// the virtual shapeOn. Closing the editor only clears the global: unlike SimMarker's handler,
// the ghosts and the shape stay as they are.
//@WRITTEN 0x0048ded4 ESNavMarker::onSimEditEvent
bool ESNavMarker::onSimEditEvent( const SimEditEvent *event )
{
   if( event->editorId == SimMissionEditorId )
   {
      if( event->state )
      {
         esNavMarkerEditorOpen = true;
         ghostsOn();
         shapeOn();
      }
      else
         esNavMarkerEditorOpen = false;
      return true;
   }
   return false;
}

// The team bit of a team number 0..3 (1 << index), 0 for any other number; inspectRead's range
// test is repeated inside it.
static inline UInt8 teamBitFromIndex( Int32 index )
{
   return (UInt8) ( ( index >= 0 && index < 4 ) ? ( 1 << index ) : 0 );
}

// The mission editor's inspector hands back the marker's fields: SimMarker's (position, rotation)
// first, then the name as a tag from the IDNAV_* defines, the team colour as a team number, the
// team that can see it (a number 0..3 becomes that team's bit, anything else all teams) and the
// Active flag.  A read marks the ground alignment stale.
//@WRITTEN 0x0048df10 ESNavMarker::inspectRead
void ESNavMarker::inspectRead( Inspect *inspect )
{
   Parent::inspectRead( inspect );

   Bool listDefines;
   inspect->read( IDITG_NAV_NAME, &listDefines, (Inspect::IString) 0, nameTag );
   nameString = SimTagDictionary::getString( nameTag );

   Int32 colorTeam;
   inspect->read( IDITG_NAV_COLOR, colorTeam );
   colorIndex = teamColourCode( colorTeam );

   Int32 owner;
   inspect->read( IDITG_NAV_OWNER, owner );
   if( owner >= 0 && owner < 4 )
      teamMask = teamBitFromIndex( owner );
   else
      teamMask = 0x0f;

   inspect->read( IDITG_NAV_ACTIVE, displayable );
   groundAlignmentStale = 1;
}

// The same four fields in the same order, after SimMarker's: the name tag (listing the IDNAV_*
// defines), the team number of the colour code, the team that can see it (0xf, all teams, reads
// as -1) and Active.
//@WRITTEN 0x0048e030 ESNavMarker::inspectWrite
void ESNavMarker::inspectWrite( Inspect *inspect )
{
   Parent::inspectWrite( inspect );

   inspect->write( IDITG_NAV_NAME, true, "IDNAV_*", nameTag );
   inspect->write( IDITG_NAV_COLOR, bitMaskToIndex( teamMaskFromColourCode( colorIndex ) ) );
   Int32 owner = teamMask;
   if( teamMask == 0x0f )
      owner = -1;
   inspect->write( IDITG_NAV_OWNER, owner );
   inspect->write( IDITG_NAV_ACTIVE, displayable );
}

// The persistent registration: the loader and the ghost path both need it.
IMPLEMENT_PERSISTENT_TAGS( ESNavMarker, FOURCC( 'E', 'S', 'N', 'M' ), ESNavMarkerPersTag );

// Writes the name string, the colour byte, the team mask (4 bits) and the displayable flag, then
// the parent's update last, mirroring unpackUpdate. A client reads exactly what this writes.
//@WRITTEN 0x0048e124 ESNavMarker::packUpdate
DWORD ESNavMarker::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   stream->writeString( nameString );
   stream->write( colorIndex );
   stream->writeInt( teamMask, 4 );
   stream->writeFlag( displayable );

   return Parent::packUpdate( gm, mask, stream );
}

// The ghost path: it reads four things where `read` reads five, in a different order and
// encoding, and calls the parent last rather than first, so the marker's own fields come first
// on the wire and the transform after them. Reversing that would consume the same number of bits
// and put every value in the wrong field.
void ESNavMarker::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   // Set, not read: no bits are consumed here.
   groundAlignmentStale = 1;

   // stable build: readString writes up to 255 characters and a NUL; the name is cut to the 83 that nameBuf[84] holds
   {
      char readBuf[ 256 ];
      stream->readString( readBuf );
      strncpy( nameBuf, readBuf, sizeof( nameBuf ) - 1 );
      nameBuf[ sizeof( nameBuf ) - 1 ] = 0;
   }
#line 534

   // The pointer is aimed at the buffer just filled, not resolved through the tag dictionary:
   // the wire carries the name itself, not a tag.
   nameString = nameBuf;

   stream->read( &colorIndex );
   teamMask = (UInt8) stream->readInt( 4 );
   displayable = stream->readFlag();

   Parent::unpackUpdate( gm, stream );
}

// Four format versions behind one reader; a reader that consumes the wrong number of bytes
// desynchronises the stream for every object after it. The version is not in the record header:
// the first byte is read speculatively, and if it is 0x63 ('c') it was a sentinel rather than the
// field, and a 4-byte version plus the real field follow it. No sentinel means version 1.
Persistent::Base::Error ESNavMarker::read( StreamIO &sio, int a, int b )
{
   Error error = Parent::read( sio, a, b );
   if( error != Ok )
      return error;

   int version;

   sio.read( &colorIndex );

   if( colorIndex == ESNavMarkerVersionSentinel )
   {
      sio.read( &version );
      sio.read( &colorIndex );

      if( version < 4 )
         colorIndex = teamColourCodeFromMask( colorIndex );
   }
   else
      version = 1;

   sio.read( &teamMask );

   if( version < 3 )
   {
      // The legacy branch reads a length and then `len` bytes straight into the nameString
      // member, with no scratch buffer and no clamp; nameString is then overwritten from nameTag
      // below, which this path never read: the tag it resolves is bytes 4..7 of those bytes.
      Int32 len;
      sio.read( &len );

      if( len > 1 )
         sio.read( len, &nameString );
   }
   else
      sio.read( &nameTag );

   nameString = SimTagDictionary::getString( nameTag );

   if( version >= 2 )
      sio.read( sizeof( displayable ), &displayable );
   else
      displayable = 1;

   groundAlignmentStale = 1;

   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}

// Writes the current format only: the 0x63 sentinel (1 byte), the version (4 bytes, from
// ESNavMarkerPersistVersion), colorIndex and teamMask (1 byte each), nameTag (4 bytes) and
// displayable (1 byte).
Persistent::Base::Error ESNavMarker::write( StreamIO &sio, int a, int b )
{
   Error error = Parent::write( sio, a, b );
   if( error != Ok )
      return error;

   // The sentinel goes out through the field itself, which is put back straight after.
   int savedColorIndex = colorIndex;
   colorIndex = ESNavMarkerVersionSentinel;
   sio.write( colorIndex );
   colorIndex = savedColorIndex;

   Int32 version = ESNavMarkerPersistVersion;
   sio.write( version );
   sio.write( colorIndex );
   sio.write( teamMask );
   sio.write( nameTag );
   sio.write( sizeof( displayable ), (void *)&displayable );

   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}

// The nav-marker event's registration (tag 0x46b). Its constructor is inline in esNavMarker.h.
IMPLEMENT_PERSISTENT_TAG( ESNavMarkerEvent, NavMarkerEventType );

// The marker's ghost index is asked even for a null marker (no test); a flag says whether it is
// a ghost (index != -1), and only then the 10-bit index; then the event's own flag.
//@WRITTEN 0x0048e458 ESNavMarkerEvent::pack
void ESNavMarkerEvent::pack( SimManager *, Net::PacketStream *ps, BitStream *bstream )
{
   int index = ps->getGhostManager()->getGhostIndex( marker );
   if( bstream->writeFlag( index != -1 ) )
      bstream->writeInt( index, 10 );
   bstream->writeFlag( flag );
}

// The ghost manager is taken first and the marker cleared, then: flag, 10-bit ghost index
// resolved and cast to ESNavMarker; the event's flag. The PlayerPacketStreamClient is
// dynamic_cast from the manager's object without a null test; when it has a control object the
// event is addressed to that object's id ({ 0, id, 0 }), otherwise the marker's id (or -1 for no
// marker) goes to the order-marker mailbox and the address stays as it was.
//@WRITTEN 0x0048e4a8 ESNavMarkerEvent::unpack
void ESNavMarkerEvent::unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream )
{
   // stable build: only a server sends ESNavMarkerEvent (esPostNavMarkerOrderEvent, to a rep; the unpack fills the order-marker mailbox and reaches the PSC without a test); a stock client's copy of the
   // command addresses ids it holds no stream to.  A server refuses one, as SimMessageEvent.
   if( !verifyNotServer( manager ) )
      return;
#line 646
   Net::GhostManager *gm = ps->getGhostManager();
   marker = 0;
   if( bstream->readFlag() )
   {
      Int32 ghostIndex = bstream->readInt( 10 );
      marker = dynamic_cast<ESNavMarker *>( gm->resolveGhost( ghostIndex ) );
   }
   flag = bstream->readFlag();
   PlayerPacketStreamClient *psc = dynamic_cast<PlayerPacketStreamClient *>( manager->findObject( PlayerPSCId ) );
   Vehicle *controlObject = psc->ssGetControlObject();
   if( controlObject )
      address.set( controlObject->getId() );
   else
      ssOrderMarkerMailbox = marker ? marker->getMarkerId() : -1;
}

// Posts an order-marker event to a client: the event carries the marker and the caller's flag
// (stored over the constructor's 1). The client id is put in both the address's objectId and
// managerId; managerId is the routing key that sends the event to that client, and the
// receiver's unpack overwrites the address when it has a control object.
// The event is posted with postCurrentEvent, which stamps its time; postEvent would leave the
// time uninitialised. clientIdCell is the address of the client rep's id field, dereferenced here.
void esPostNavMarkerOrderEvent( SimManager *manager, ESNavMarker *marker,
                                const Int32 *clientIdCell, bool flag )
{
   ESNavMarkerEvent *ev = new ESNavMarkerEvent;

   ev->flag   = flag;                         // over the constructor's 1
   ev->marker = marker;

   ev->address.set( *clientIdCell, *clientIdCell );   // the same value in both fields, on purpose

   // postCurrentEvent, not postEvent: postEvent would leave the event time uninitialised.
   manager->postCurrentEvent( ev );
}


