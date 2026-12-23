//
// staticInterior.cpp -- StaticInterior, recovered from Starsiege.exe (ctor) and
// (read).  See inc/staticInterior.h for the layout and the base-compatibility check.
//
#include <grdFile.h>
#include <simAction.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <staticInterior.h>
#include <ssHercQuery.h>
#include <ssTags.h>
#include <console.h>

//---------------------------------------------------------------------------------------------
// The persistent registration.  The tag is a bare integer rather than a fourcc -- 0x10c -- which is
// how the loader reported it, and why it printed as "...." and looked for a while like a fifth
// missing class rather than a real one.
//
IMPLEMENT_PERSISTENT_TAG( StaticInterior, 0x0000010c );

static Int32 StaticInteriorPersistVersion = 3;

StaticInterior::StaticInterior()
{
   type.set( ObjectType );
   type.clear( SimInteriorObjectType );

   team = 0;
   sensorVisible = 1;
   scriptFunctionsStale = true;

   field488 = 0;
   onAddFunction = 0;
   onAttackedFunction = 0;
   onEnabledFunction = 0;
   onDisabledFunction = 0;
   onDestroyedFunction = 0;
}

//---------------------------------------------------------------------------------------------
// function names, then the base.
//@WRITTEN 0x00458bc0 StaticInterior::~StaticInterior
StaticInterior::~StaticInterior()
{
   delete [] onAddFunction;
   delete [] onAttackedFunction;
   delete [] onEnabledFunction;
   delete [] onDisabledFunction;
   delete [] onDestroyedFunction;
}

//---------------------------------------------------------------------------------------------
// A symbol for main.cpp to reference, so this object is pulled out of the library.
//
// An object named in tlink32's object field has its static initialisers run in a different order
// relative to the library, and the TaggedClass constructor here then calls typeid() before the RTTI
// it needs is initialised -- which silently registers the tag under a garbage class name and faults
// when the loader constructs through it. Measured, not theorised: ESNM resolved to "\xbe\xa8" while
// forced, and to ESNavMarker when referenced.
//---------------------------------------------------------------------------------------------
// The type word. The bit each writer moves is the sensor-visible one, or none when sensorVisible is clear.
//---------------------------------------------------------------------------------------------
static inline UInt32 staticInteriorTargetBit( const StaticInterior *s )
{
   return s->sensorVisible ? 0x20000 : 0;
}

// Resolves "<objectName>::<suffix>", then "<script class>::<suffix>", then the bare suffix, to the
// first the console knows as a function; *out gets a strnew copy or 0.
void StaticInterior::lookupScriptFunction( const char *suffix, const char *objectName, char **out )
{
   char buf[ 256 ];
   *out = 0;
   if( objectName )
   {
      strcpy( buf, objectName );
      strcat( buf, "::" );
      strcat( buf, suffix );
      if( Console->isFunction( buf ) )
         *out = strnew( buf );
   }
   if( !*out && field488 )
   {
      strcpy( buf, field488 );
      strcat( buf, "::" );
      strcat( buf, suffix );
      if( Console->isFunction( buf ) )
         *out = strnew( buf );
   }
   if( !*out )
   {
      if( Console->isFunction( suffix ) )
         *out = strnew( suffix );
   }
}

// Re-resolves the five structure:: handlers once per stale mark.
void StaticInterior::lookupScriptFunctions()
{
   if( scriptFunctionsStale )
   {
      delete [] onAddFunction;
      delete [] onAttackedFunction;
      delete [] onEnabledFunction;
      delete [] onDisabledFunction;
      delete [] onDestroyedFunction;
      const char *name = getName();
      lookupScriptFunction( "structure::onAdd", name, &onAddFunction );
      lookupScriptFunction( "structure::onAttacked", name, &onAttackedFunction );
      lookupScriptFunction( "structure::onEnabled", name, &onEnabledFunction );
      lookupScriptFunction( "structure::onDisabled", name, &onDisabledFunction );
      lookupScriptFunction( "structure::onDestroyed", name, &onDestroyedFunction );
      scriptFunctionsStale = false;
   }
}

// Calls the console function named by *functionName with the remaining (argc - 1) string
// arguments; 0 when the function did not resolve.
const char *StaticInterior::executeTriggerScriptCommand( int argc, char **functionName, ... )
{
   const char *argv[ 16 ];
   va_list args;
   va_start( args, functionName );
   lookupScriptFunctions();
   if( !*functionName )
      return 0;
   argv[ 0 ] = *functionName;
   for( int i = 1; i < argc; i++ )
      argv[ i ] = va_arg( args, const char * );
   return Console->execute( argc, argv, 0 );
}

void StaticInterior::shapeFlagsChanged()
{
   Parent::shapeFlagsChanged();
   if( testShapeFlag( SFIsDestroyed ) )
   {
      type.clear( staticInteriorTargetBit( this ) );
      executeTriggerScriptCommand( 2, &onDestroyedFunction, objectIdString );
   }
}

// An edit event marks the script handlers stale and goes on to the base; a damage event is
// answered here.
//@ 0x00458fa4
bool StaticInterior::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimDamageEventType:
         return onDamageEvent( (const SimDamageEvent *) event );
      case SimEditEventType:
         scriptFunctionsStale = true;
      default:
         return Parent::processEvent( event );
   }
}

// The shape's own damage handling, then, for a plain (General) hit, the structure::onAttacked
// handler gets the object id and the attacker's id as text.
//@ 0x00458fc8
bool StaticInterior::onDamageEvent( const SimDamageEvent *event )
{
   char attackerId[ 8 ];

   onSimDamageEvent( event );
   if( event->damageType == SimDamageEvent::General )
   {
      itoa( event->origin, attackerId, 10 );
      executeTriggerScriptCommand( 3, &onAttackedFunction, objectIdString, attackerId );
   }
   return true;
}

// The class must answer the sweep's visibility query itself: without this it fell through to
// SimInteriorShape and answered false every time.
//@ 0x00459018
bool StaticInterior::processQuery( SimQuery *query )
{
   switch( query->type )
   {
      case SS_QUERY_VEHICLE_STATE:
         return fillMinimalRenderQueryReplyIfEnabled( (SSVehicleStateQuery *) query );
      default:
         return Parent::processQuery( query );
   }
}

// The minimal visibility reply: StaticShape's fillMinimalRenderQueryReplyIfVisible with one enable
// byte and the team.
//@ 0x00459030
bool StaticInterior::fillMinimalRenderQueryReplyIfEnabled( SSVehicleStateQuery *reply )
{
   if( sensorVisible )
   {
      reply->objectType = getType();
      reply->teamMask = team;
      reply->signatureWeight = 2.0f;
      reply->flags = 0;
      return true;
   }
   return false;
}

// On the server marks the script handlers stale, writes the object id into objectIdString and
// runs the structure::onAdd and structure::onEnabled handlers.
bool StaticInterior::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   if( m_pDamageParent != NULL )
      type.clear( staticInteriorTargetBit( this ) );
   else
      type.set( staticInteriorTargetBit( this ) );
   if( manager->isServer() )
   {
      scriptFunctionsStale = true;
      itoa( getId(), objectIdString, 10 );
      executeTriggerScriptCommand( 2, &onAddFunction, objectIdString );
      executeTriggerScriptCommand( 2, &onEnabledFunction, objectIdString );
   }
   return true;
}

void StaticInterior::setDamageParent( SimShapeGroupRep *io_pParent )
{
   Parent::setDamageParent( io_pParent );
   if( m_pDamageParent != NULL )
      type.clear( staticInteriorTargetBit( this ) );
   else
      type.set( staticInteriorTargetBit( this ) );
}

void StaticInterior::clearDamageParent()
{
   Parent::clearDamageParent();
   type.set( staticInteriorTargetBit( this ) );
}

// Unlike its siblings the parent read comes last; the class reads its own version word, not the
// one passed in: the record's own version, then the team byte, the script class name, and (from
// version 3) the sensor-visible byte. Writing it the usual way round, parent first, would consume the
// parent's bytes first and desynchronise everything after this record. The `version` parameter is
// passed through to the parent untouched.
Persistent::Base::Error StaticInterior::read( StreamIO &sio, int version, int user )
{
   int ownVersion;
   sio.read( sizeof( ownVersion ), (void *) &ownVersion );

   sio.read( &team );

   sio.readCharString( &field488 );

   if( ownVersion >= 3 )
   {
      UInt8 flag;
      sio.read( sizeof( flag ), (void *) &flag );
      sensorVisible = ( flag == 1 );
   }

   return Parent::read( sio, version, user );
}

// The twin of read: the version word, the team byte, the string, the visibility byte, then the base.
//@WRITTEN 0x004591fc StaticInterior::write
Persistent::Base::Error StaticInterior::write( StreamIO &sio, int version, int user )
{
   sio.write( StaticInteriorPersistVersion );
   sio.write( team );
   sio.writeCharString( field488 );
   UInt8 flag = sensorVisible ? 1 : 0;
   sio.write( flag );
   return Parent::write( sio, version, user );
}

// The editor's inspector fields: team, the script class name and sensorable.
//@ 0x00459280
void StaticInterior::inspectRead( Inspect *insp )
{
   team = insp->readFieldTemplateHeader();

   char scriptClass[ Inspect::MAX_STRING_LEN + 1 ];
   insp->read( IDCOMEDIT_ITG_CLASSNAME, scriptClass );
   delete [] field488;
   field488 = !scriptClass ? 0 : strcpy( new char[ strlen( scriptClass ) + 1 ], scriptClass );   // the inlined string copy, as StaticShape's

   insp->read( IDITG_SENSORABLE, sensorVisible );
   insp->readDivider();
   Parent::inspectRead( insp );
}

//@ 0x00459340
void StaticInterior::inspectWrite( Inspect *insp )
{
   insp->writeFieldTemplateBlock( team );

   insp->write( IDCOMEDIT_ITG_CLASSNAME, (Inspect::IString) field488 );

   insp->write( IDITG_SENSORABLE, sensorVisible );
   insp->writeDivider();
   Parent::inspectWrite( insp );
}

// The other half of the ghost pair with unpackUpdate: four bits (the team) then one (sensorVisible), in
// that order. The parent's return value is propagated rather than a fresh mask invented, because a
// packUpdate's return is the retry mask and inventing one would change what gets re-sent.
DWORD StaticInterior::packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream )
{
   DWORD retMask = Parent::packUpdate( gm, mask, stream );

   stream->writeInt( (DWORD) team, 4 );
   stream->writeFlag( sensorVisible );

   return retMask;
}

// The ghost path: SimInteriorShape::unpackUpdate first, then this class's own fields, four bits then
// one, so a StaticInterior ghost record is its parent's plus exactly five bits. The parent needed no
// work: its unpackUpdate was checked against the engine's SimInteriorShape and agrees step for step.
void StaticInterior::unpackUpdate( Net::GhostManager *gm, BitStream *stream )
{
   Parent::unpackUpdate( gm, stream );

   team = (UInt8) stream->readInt( 4 );
   sensorVisible = stream->readFlag();
}

