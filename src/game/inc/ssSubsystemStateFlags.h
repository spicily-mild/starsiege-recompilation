#ifndef _SSSUBSYSTEMSTATEFLAGS_H_
#define _SSSUBSYSTEMSTATEFLAGS_H_

// The flag-byte buffer packSubsystemStateFlags writes and the vehicle-state reader decodes (
// ssJoinEvents.cpp), and the reader-side functions Vehicle::unpackVehicleState calls.
#include <types.h>

class SSShieldRecord;
class  BitStream;

class SSPvsFlagBuf
{
public:
   bool  b[ 8 ];                     // flags a b c d, c-sign, d-sign
   Int32 v8;                           // the bits1-wide value
   Int32 vC;                           // the bits2-wide value
   void unpackSubsystemStateFlags( BitStream *bs, Int32 bits1, Int32 unused, Int32 bits2 );
   void packSubsystemStateFlags( BitStream *bs, Int32 bits1, Int32 unused, Int32 bits2 ) const;
};


#endif
