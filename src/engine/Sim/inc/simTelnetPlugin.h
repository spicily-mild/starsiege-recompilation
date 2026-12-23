#ifndef _H_SIMTELNETPLUGIN
#define _H_SIMTELNETPLUGIN

#include "winsock.h"

class SimTelnetPlugin: public SimConsolePlugin, public CMDConsumer
{
   enum State
   {
      EnteringPassword,
      Connected,
   };

   struct TelnetClient
   {
      SOCKET fd;
      char curLine[CMDConsole::MaxLineLength];
      int curPos;
      int state;
      int passcount;
      DWORD addr;          // stable build: the peer's IPv4 address (network order), for the login lockout
#line 21
   };
   // stable build: failed logins per address, a fixed table (no allocation a peer can grow); the oldest entry is
   // reused when it is full.  $Telnet::maxFailedLogins (default 8, 0 = stock: no lockout), $Telnet::lockoutSeconds (60).
   enum { MaxLoginFailures = 32 };
   struct LoginFailure
   {
      DWORD addr;
      int fails;
      DWORD lastTick;
      DWORD lockUntil;
      bool locked;
   };
   LoginFailure loginFailures[MaxLoginFailures];
   bool emptyPasswordNoted;
   bool addressLocked(DWORD addr);
   void noteFailedLogin(DWORD addr);
   void clearFailedLogins(DWORD addr);

#line 22
   int maxConnections;
   SOCKET acceptSocket;
   int acceptPort;
   Vector<TelnetClient> connectionList;
public:
   SimTelnetPlugin();
   ~SimTelnetPlugin();
	void init();
	void endFrame();
	const char *consoleCallback(CMDConsole*,int id,int argc,const char *argv[]);
   void consoleCallback(CMDConsole *, const char *consoleLine);
};

#endif

