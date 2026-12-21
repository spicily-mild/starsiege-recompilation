//----------------------------------------------------------------------------

// Console script evaluation service

//----------------------------------------------------------------------------

#include "simConsoleEvent.h"
#include "simGame.h"

//----------------------------------------------------------------------------

IMPLEMENT_PERSISTENT_TAG(SimConsoleEvent, SimConsoleEventType);
IMPLEMENT_PERSISTENT(SimConsoleScheduler);

// stable build: an eval string (argc == -1) that fits argBuffer goes there as before; a longer one is
// kept in an owned heap copy (freed by ~SimConsoleEvent), so no length is cut and no heap is overrun.
void SimConsoleEvent::setEvalText(const char *text)
{
   delete [] longEvalText;
   longEvalText = NULL;
   int len = strlen(text);
   if(len < (int) sizeof(argBuffer))
      strcpy(argBuffer, text);
   else
   {
      longEvalText = new char[len + 1];
      strcpy(longEvalText, text);
      argBuffer[0] = 0;
   }
}

#line 15
void SimConsoleEvent::postFocused(const char *buf, bool in_echo, int privLevel)
{
   SimConsoleEvent *evt = new SimConsoleEvent;
   evt->address.objectId = 0;
   evt->setEvalText(buf);   // stable build: was strcpy into argBuffer (twice), unbounded
   evt->privilegeLevel = privLevel;
   evt->argc = -1;
   evt->echo = in_echo;
#line 26

   SimManager *manager = SimGame::get()->getManager();
   if(manager)
      manager->postCurrentEvent(evt);
   else
      delete evt;
}

void SimConsoleEvent::post(SimManager *manager, SimObjectId managerId, int argc, const char **argv)
{
   SimConsoleEvent *evt = new SimConsoleEvent;
   evt->address.managerId = managerId;
   evt->flags |= SimEvent::Guaranteed | SimEvent::Ordered;
   int len = 0;
   if(argc > MaxArgs)
   {
      delete evt;   // stable build: 1.004 and retail 1.000 (0x5916A4) returned here without freeing evt
#line 41
      return;
   }
#line 42
   int i;
   for(i = 0; i < argc;i ++)
   {
      int slen = strlen(argv[i]) + 1;
      if(len + slen  > MaxBufferSize)
      {
         delete evt;   // stable build: same leak as above (retail 0x5916A4 too)
#line 47
         return;
      }
#line 48
      strcpy(evt->argBuffer + len, argv[i]);
      evt->argv[i] = evt->argBuffer + len;
      len += slen;
   }
   evt->argc = argc;
   manager->postCurrentEvent(evt);
}

void SimConsoleEvent::schedule(SimManager *manager, const char *evalString, float timeDelta)
{
   SimConsoleEvent *evt = new SimConsoleEvent;
   evt->address.objectId = SimConsoleSchedulerId;
   evt->setEvalText(evalString);   // stable build: was an unbounded strcpy (retail 0x5917B8 too)
   evt->time = manager->getCurrentTime() + timeDelta;
   evt->argc = -1;
   evt->privilegeLevel = 0;
   evt->echo = false;

   manager->postEvent(evt, false);
}

// unpack reads the same 5-bit count, then the strings.
//@WRITTEN 0x005a0230 SimConsoleEvent::pack
void SimConsoleEvent::pack(SimManager *manager, Net::PacketStream *ps, BitStream *bstream)
{
   manager;
   ps;

   bstream->writeInt(argc, ArgCountBits);
   int i;
   for(i = 0; i < argc; i++)
      bstream->writeString(argv[i]);
}

void SimConsoleEvent::unpack(SimManager *manager, Net::PacketStream *ps, BitStream *bstream)
{
   ps;
   manager;
   
   argc = bstream->readInt(ArgCountBits);
   int i;
   int len = 0;
   strcpy(argBuffer, "remote");
   bstream->readString(argBuffer + 6);
   len += strlen(argBuffer) + 1;
   argv[0] = argBuffer;
   argv[1] = argBuffer + len;
   sprintf(argBuffer + len, "%d", sourceManagerId);
   len += strlen(argBuffer + len) + 1;

   argc--;
   for(i = 0; i < argc; i++)
   {
      argv[i + 2] = argBuffer + len;
      bstream->readString(argBuffer + len);
      len += strlen(argBuffer + len) + 1;
      if(len >= MaxBufferSize)
         break;
   }
   argc = i + 2;

   char buf[1024];
   sprintf(buf, "%s(", argv[0]);
   for(i = 1; i < argc; i++)
   {
      strcat(buf, argv[i]);
      if(i != argc - 1)
         strcat(buf, ", ");
   }
   strcat(buf, ")");

   Console->dbprintf(2, "RCMD: %d => %s", manager->getId(), buf);


   // ok, send this right to the console (c/o the manager)
   address.objectId = 0;
   privilegeLevel = 0; // change this later
   echo = false;
}

SimConsoleScheduler::SimConsoleScheduler()
{
   id = SimConsoleSchedulerId;
}
