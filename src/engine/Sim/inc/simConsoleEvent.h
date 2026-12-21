//----------------------------------------------------------------------------


//----------------------------------------------------------------------------

#ifndef _SIMCONSOLE_H_
#define _SIMCONSOLE_H_

#include <sim.h>


//----------------------------------------------------------------------------

class SimConsoleEvent: public SimEvent
{
public:
	SimConsoleEvent() { type = SimConsoleEventType; longEvalText = NULL; }
   // stable build: a heap copy of an eval string that does not fit argBuffer (1.004 and retail 1.000
   // 0x5915B0, 0x5917B8 and the schedule arm of 0x58CE18 strcpy any length into the 768-byte buffer).
   ~SimConsoleEvent() { delete [] longEvalText; }
#line 18
   Int32 argc;
   bool echo;
   int privilegeLevel;
   enum {
      MaxArgs = 31,
      ArgCountBits = 5,
      MaxBufferSize = 512
   };

   const char *argv[MaxArgs + 1];
   char argBuffer[MaxBufferSize + 256];
   char *longEvalText;   // stable build: NULL, or an owned copy of an eval string too long for argBuffer

   void setEvalText(const char *text);
   const char *getEvalText() const { return longEvalText ? longEvalText : argBuffer; }
#line 29

   static void post(SimManager *, SimObjectId managerId, int argc, const char **argv);
   static void postFocused(const char *str, bool echo, int privLevel);

   static void schedule(SimManager *, const char *evalString, float timeDelta);

   virtual void pack(SimManager *manager, Net::PacketStream *ps, BitStream *bstream);
   virtual void unpack(SimManager *manager, Net::PacketStream *ps, BitStream *bstream);

   DECLARE_PERSISTENT( SimConsoleEvent );
};

class SimConsoleScheduler : public SimObject
{
   typedef SimObject Parent;
public:
   SimConsoleScheduler();
   DECLARE_PERSISTENT( SimConsoleScheduler );
};

#endif

