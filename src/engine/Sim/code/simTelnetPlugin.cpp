#include "simConsolePlugin.h"
#include "simTelnetPlugin.h"

enum CallbackId
{
   TelnetPort,
};

SimTelnetPlugin::SimTelnetPlugin()
{
   acceptSocket = INVALID_SOCKET;
   acceptPort = -1;
   memset(loginFailures, 0, sizeof(loginFailures));   // stable build: the login lockout table
   emptyPasswordNoted = false;
#line 13

   WSADATA stWSAData;
   WSAStartup(0x0101, &stWSAData);
}

SimTelnetPlugin::~SimTelnetPlugin()
{
   Vector<TelnetClient>::iterator i;
   for(i = connectionList.begin(); i != connectionList.end(); i++)
      closesocket(i->fd);
   // stable build: 1.004 closed acceptPort (the port number, not a socket); the listening socket is closed now
   if(acceptSocket != INVALID_SOCKET)
      closesocket(acceptSocket);
#line 25
   WSACleanup();
}

void SimTelnetPlugin::init()
{
   console->addVariable(TelnetPort, "TelnetPort", this, "0");
   console->addConsumer(this);
}

void SimTelnetPlugin::consoleCallback(CMDConsole *, const char *consoleLine)
{
   // ok, spew this line out to all our subscribers...
   Vector<TelnetClient>::iterator client;
   int len = strlen(consoleLine)+1;
   for(client = connectionList.begin(); client != connectionList.end();client++)
   {
      if(client->state == Connected)
      {
         send(client->fd, consoleLine, len, 0);
         send(client->fd, "\r\n", 2, 0);
      }
   }
}

// callback to test the port variables, etc...
const char *SimTelnetPlugin::consoleCallback(CMDConsole *, int id, int argc, const char *argv[])
{
   argc;
   argv;

   if(id == TelnetPort)
   {
      int newPort;
      newPort = console->getIntVariable("TelnetPort");
      if(newPort != acceptPort)
      {
         if(acceptSocket != INVALID_SOCKET)
         {
            closesocket(acceptSocket);
            acceptSocket = INVALID_SOCKET;
         }
         acceptPort = newPort;
         if(acceptPort != -1 && acceptPort != 0)
         {
	         acceptSocket = socket (PF_INET, SOCK_STREAM, IPPROTO_TCP);
         	SOCKADDR_IN sockAddr;

         	sockAddr.sin_family = AF_INET;	
         	sockAddr.sin_port   = htons(console->getIntVariable("TelnetPort"));
         	sockAddr.sin_addr.s_addr   = INADDR_ANY;

            // stable build: a failed bind or listen (the port taken by another server) prints one line and leaves
            // no dead socket; 1.004 ignored both results and had no telnet with no message
            if(bind(acceptSocket, (LPSOCKADDR) &sockAddr, sizeof(sockAddr)) == SOCKET_ERROR ||
               listen(acceptSocket, 4) == SOCKET_ERROR)
            {
               console->printf("Telnet: port %d could not be opened (WinSock error %d), no telnet console", acceptPort, WSAGetLastError());
               closesocket(acceptSocket);
               acceptSocket = INVALID_SOCKET;
            }
            else
            {
               DWORD noblock = true;
               ioctlsocket(acceptSocket, FIONBIO, &noblock);
            }
#line 81
         }
      }
   }
   return 0;
} 

//@WRITTEN 0x00683a48 SimTelnetPlugin::endFrame
void SimTelnetPlugin::endFrame()
{
  	SOCKADDR_IN sockAddr;
   int iAddrLength = sizeof (sockAddr);			

   if(acceptSocket != INVALID_SOCKET)
   {
      // ok, see if we have any new connections:
      SOCKET newConnection;
      newConnection = accept(acceptSocket, (sockaddr *) &sockAddr, &iAddrLength);

      // stable build: a connection over $Telnet::maxConnections (default 8, 0 = stock: no limit) or from an address
      // in its login lockout is closed at once, with no console line
      if(newConnection != INVALID_SOCKET)
      {
         int maxConn = console->getIntVariable("$Telnet::maxConnections", 8);
         if((maxConn > 0 && connectionList.size() >= maxConn) || addressLocked(sockAddr.sin_addr.s_addr))
         {
            closesocket(newConnection);
            newConnection = INVALID_SOCKET;
         }
      }
#line 99
      if(newConnection != INVALID_SOCKET)
      {
   		console->printf ("Telnet connection from %i.%i.%i.%i",
   				sockAddr.sin_addr.S_un.S_un_b.s_b1,	sockAddr.sin_addr.S_un.S_un_b.s_b2,	
   				sockAddr.sin_addr.S_un.S_un_b.s_b3,	sockAddr.sin_addr.S_un.S_un_b.s_b4); 
         TelnetClient cl;
         cl.fd = newConnection;
         cl.curPos = 0;
         cl.state = EnteringPassword;
         cl.passcount = 0;
         cl.addr = sockAddr.sin_addr.s_addr;   // stable build
#line 109

         DWORD noblock = true;
         ioctlsocket(cl.fd, FIONBIO, &noblock);

         char *connectMessage = "SimEngine Telnet Provider\r\n\r\nEnter Password:";
         
         send(cl.fd, connectMessage, strlen(connectMessage)+1, 0);
         connectionList.push_back(cl);
      }
   }
   
   // see if we have any input to process...
   Vector<TelnetClient>::iterator client;
   char recvBuf[256];
   char reply[1024];

   for(client = connectionList.begin(); client != connectionList.end();)
   {
      bool eraseClient = false;
      int numBytes = recv(client->fd, recvBuf, sizeof(recvBuf), 0);
      // stable build: both erase arms (an error and a clean disconnect) now close the socket below, as Tribes does;
      // 1.004 erased the client and leaked one socket handle per dropped connection
#line 129
      if(numBytes == SOCKET_ERROR)
      {
#line 132
         if(WSAGetLastError() != WSAEWOULDBLOCK)
            eraseClient = true;
      }
      else if(numBytes == 0)
         eraseClient = true;
      else
      {
         int i;
         int replyPos = 0;
         for(i = 0; i < numBytes;i++)
         {
            // execute the current command
            if(recvBuf[i] == '\r')
            {
            }
            else if(recvBuf[i] == '\n')
            {
               reply[replyPos++] = '\r';
               reply[replyPos++] = '\n';

               client->curLine[client->curPos] = 0;
               client->curPos = 0;

               if(client->state == Connected)
               {
                  send(client->fd, reply, replyPos, 0);
                  replyPos = 0;
                  console->evaluate(client->curLine, false, NULL, 0);
                  // note - send prompt next
                  const char *prompt = console->getVariable("Console::Prompt");
                  send(client->fd, prompt, strlen(prompt), 0);
               }
               else
               {
                  client->passcount++;
                  // stable build: an empty or unset $TelnetPassword refuses every login ($Telnet::allowEmptyPassword,
                  // default false; true = stock 1.004, where a bare Enter logged in), read here at each try
                  const char *password = console->getVariable("TelnetPassword");
                  if(!*password && !console->getBoolVariable("$Telnet::allowEmptyPassword", false))
#line 168
                  {
                     if(!emptyPasswordNoted)
                     {
                        console->printf("Telnet: login refused, $TelnetPassword is empty ($Telnet::allowEmptyPassword)");
                        emptyPasswordNoted = true;
                     }
                     const char *refuseStr = "\r\nNo telnet password is set on this server.\r\n";
                     send(client->fd, refuseStr, strlen(refuseStr), 0);
                     eraseClient = true;
                     break;
                  }
                  if(addressLocked(client->addr))
                  {
                     // stable build: the address went into its lockout on another connection: no more tries here
                     eraseClient = true;
                     break;
                  }
                  if(!strcmp(client->curLine, password))
                  {
                     clearFailedLogins(client->addr);   // stable build
#line 169
                     send(client->fd, reply, replyPos, 0);
                     replyPos = 0;
                     
                     // send prompt
                     const char *prompt = console->getVariable("Console::Prompt");
                     send(client->fd, prompt, strlen(prompt), 0);
                     client->state = Connected;
                  }
                  else
                  {
                     noteFailedLogin(client->addr);   // stable build
#line 179
                     const char *sendStr;
                     if(client->passcount > 3)
                        sendStr = "Too many tries... cya.";
                     else
                        sendStr = "Nope... try agian.\r\nEnter Password:";
                     send(client->fd, sendStr, strlen(sendStr), 0);
                     if(client->passcount > 3)
                     {
                        // stable build: stop reading this buffer here (1.004 read on, so one packet held any
                        // number of tries); the socket is closed with the erase below
#line 188
                        eraseClient = true;
                        break;
#line 189
                     }
                  }
               }
            }
            else if(recvBuf[i] == '\b')
            {
               // pull the old backspace manuever...
               if(client->curPos > 0)
               {
                  client->curPos--;
                  if(client->state == Connected)
                  {
                     reply[replyPos++] = '\b';
                     reply[replyPos++] = ' ';
                     reply[replyPos++] = '\b';
                  }
               }
            }
            else if(client->curPos < CMDConsole::MaxLineLength-1)
            {
               client->curLine[client->curPos++] = recvBuf[i];
               // don't echo password chars...
               if(client->state == Connected)
                  reply[replyPos++] = recvBuf[i];
            }
         }
         if(replyPos)
            send(client->fd, reply, replyPos, 0);
      }
      if(eraseClient)
      {
         closesocket(client->fd);   // stable build: every erase closes the socket
#line 219
         connectionList.erase(client);
      }
#line 220
      else
         client++;
   }
}

//------------------------------------------------------------------------------
// stable build: the login lockout.  An address with $Telnet::maxFailedLogins failed tries (default 8, two connections
// of 4 tries; 0 = stock, no lockout) is refused for $Telnet::lockoutSeconds (default 60).  The table is fixed
// (MaxLoginFailures entries); when it is full the entry used longest ago is reused.

bool SimTelnetPlugin::addressLocked(DWORD addr)
{
   DWORD now = GetTickCount();
   for(int i = 0; i < MaxLoginFailures; i++)
   {
      LoginFailure &f = loginFailures[i];
      if(f.locked && f.addr == addr)
      {
         if(int(f.lockUntil - now) > 0)
            return true;
         f.locked = false;
         f.fails = 0;
      }
   }
   return false;
}

void SimTelnetPlugin::noteFailedLogin(DWORD addr)
{
   int maxFails = console->getIntVariable("$Telnet::maxFailedLogins", 8);
   if(maxFails <= 0)
      return;
   DWORD now = GetTickCount();
   LoginFailure *entry = NULL;
   int i;
   for(i = 0; i < MaxLoginFailures && !entry; i++)
      if((loginFailures[i].fails || loginFailures[i].locked) && loginFailures[i].addr == addr)
         entry = &loginFailures[i];
   if(!entry)
   {
      // a free entry, else the one used longest ago
      entry = &loginFailures[0];
      for(i = 0; i < MaxLoginFailures; i++)
      {
         LoginFailure &f = loginFailures[i];
         if(!f.fails && !f.locked)
         {
            entry = &f;
            break;
         }
         if(now - f.lastTick > now - entry->lastTick)
            entry = &f;
      }
      entry->addr = addr;
      entry->fails = 0;
      entry->locked = false;
   }
   if(entry->locked && int(entry->lockUntil - now) <= 0)
   {
      entry->locked = false;   // its lockout ran out: count afresh
      entry->fails = 0;
   }
   entry->lastTick = now;
   if(++entry->fails >= maxFails)
   {
      int seconds = console->getIntVariable("$Telnet::lockoutSeconds", 60);
      if(seconds < 1)
         seconds = 1;
      entry->locked = true;
      entry->lockUntil = now + DWORD(seconds) * 1000;
      entry->fails = 0;
      const unsigned char *b = (const unsigned char *) &addr;
      console->printf("Telnet: %d failed logins from %d.%d.%d.%d, refused for %d s", maxFails, b[0], b[1], b[2], b[3], seconds);
   }
}

void SimTelnetPlugin::clearFailedLogins(DWORD addr)
{
   for(int i = 0; i < MaxLoginFailures; i++)
      if(loginFailures[i].addr == addr && !loginFailures[i].locked)
         loginFailures[i].fails = 0;
}
