//
// ssSoundTrigger.cpp -- SimSoundCockpit.  See inc/ssSoundTrigger.h.
//
#include <grdFile.h>
#include <simAction.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssSoundTrigger.h>
#include <commonEditor.strings.h>
#include <simSoundSequence.h>
#include <simEv.h>

//@ 0x0055164c
SimSoundCockpit::SimSoundCockpit()
{
   channel = -1;
   soundId = 0;
}

//@ 0x0055166c
bool SimSoundCockpit::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      onEvent( SimTriggerEvent );
   }
   return false;
}

//@ 0x00551680
void SimSoundCockpit::inspectRead( Inspect *insp )
{
#if STARSIEGE_VERSION >= 1004
   Parent::inspectRead( insp );     // 1.004 calls SimObject's first
#endif
   insp->read( IDCOMEDIT_ITG_SOUND, (Int32 &) soundId );
   insp->read( IDCOMEDIT_ITG_CHANNEL, channel );

   if( channel < -1 )
      channel = -1;
   if( channel >= SimSoundSequence::maxChannel )
      channel = SimSoundSequence::maxChannel - 1;
}

//@ 0x005516f0
void SimSoundCockpit::inspectWrite( Inspect *insp )
{
#if STARSIEGE_VERSION >= 1004
   Parent::inspectWrite( insp );    // 1.004 calls SimObject's first
#endif
   insp->write( IDCOMEDIT_ITG_SOUND, (Int32) soundId );
   insp->write( IDCOMEDIT_ITG_CHANNEL, channel );
}

//@ 0x00551748
bool SimSoundCockpit::onSimTriggerEvent( const SimTriggerEvent *event )
{
   return false;
}

// The registration: getClass is emitted here, between onSimTriggerEvent and read, as in the original.
IMPLEMENT_PERSISTENT_TAG( SimSoundCockpit, 0x00000105 );

//@ 0x00551754
Persistent::Base::Error SimSoundCockpit::read( StreamIO &sio, int version, int user )
{
   sio.read( (Int32 *) &soundId );
   sio.read( &channel );

   return ( sio.getStatus() == STRM_OK ) ? Ok : ReadError;
}

//@ 0x0055179c
Persistent::Base::Error SimSoundCockpit::write( StreamIO &sio, int version, int user )
{
   sio.write( (Int32) soundId );
   sio.write( channel );

   return ( sio.getStatus() == STRM_OK ) ? Ok : WriteError;
}
