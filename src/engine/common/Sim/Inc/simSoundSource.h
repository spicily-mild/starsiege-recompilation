//------------------------------------------------------------------------------
// Description 
//    
// $Workfile$
// $Revision$
// $Author  $
// $Modtime $
//
//------------------------------------------------------------------------------

#ifndef _SIMSOUNDSOURCE_H_
#define _SIMSOUNDSOURCE_H_

#include "simMarker.h"
#include <soundFX.h>

class SimSoundSource : public SimMarker
{
   private:
      typedef SimMarker Parent;   	
   
      Int32 channel;
      DWORD soundId;

   public:
      SimSoundSource();
   
   protected:
      // default shape for the object (defined inline below the class)
      Int32 getDefaultShape();

		// Query Handlers
      
		// Event Handlers
      bool onSimTriggerEvent(const SimTriggerEvent *event);
      
   public:
		bool processEvent(const SimEvent *);
		void inspectRead(Inspect* inspect);
		void inspectWrite(Inspect* inspect);
		
      // Persistent IO
		DECLARE_PERSISTENT(SimSoundSource);
		Error read(StreamIO &, int version, int);
		Error write(StreamIO &, int version, int);
};

// Returns 1000005.  Out of the class
// body only so the marker can sit on a column-0 head; the emitted inline is unchanged.
//@WRITTEN 0x00686ab8 SimSoundSource::getDefaultShape
inline Int32 SimSoundSource::getDefaultShape()
{
   return IDCOMEDIT_SHP_2M_CUBE;
}

#endif //_SIMSOUNDSOURCE_H_
					 		