//
// ssSoundTrigger.h -- the trigger-sound marker object of the original's mission editor.
//
//    persistent tag   0x00000105, original size 0x54, constructor
//    base             SimObject, directly (not SimMarker like SimSoundSource): it has no transform
//    name             SimSoundCockpit: the original's type descriptors name it
#ifndef _SSSOUNDTRIGGER_H_
#define _SSSOUNDTRIGGER_H_

#include <simBase.h>
#include <inspect.h>

class SimSoundCockpit : public SimObject
{
   protected:
      typedef SimObject Parent;

   public:
      DECLARE_PERSISTENT( SimSoundCockpit );

      Int32 channel;      // ctor -1; clamped to -1 .. 31 on inspectRead
      DWORD soundId;      // ctor 0

      SimSoundCockpit();

      bool onSimTriggerEvent( const SimTriggerEvent *event );

      bool processEvent( const SimEvent *event );
      void inspectRead( Inspect *insp );
      void inspectWrite( Inspect *insp );

      Error read( StreamIO &sio, int version, int user );
      Error write( StreamIO &sio, int version, int user );
};

#endif
