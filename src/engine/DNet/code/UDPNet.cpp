// udp.cpp contains code for UDPTransport and UDPVC classes

#include "dnet.h"
#include "udpnet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#line 8

#include "logfile.h"
#include "m_random.h"
extern class LogFile log_file;

namespace DNet  {

int gPacketLoss = 0;
static Random plRandom;
static void dnsInit();   // stable build (heartbeat DNS): the host name cache, below
#line 17

UDPTransport::UDPTransport(Session *ssn) : Transport(ssn)
{
   WSADATA stWSAData;
   WSAStartup(0x0101, &stWSAData);

   log_file.log("WSAStartup with max sockets %ld",(long)stWSAData.iMaxSockets);

   dnsInit();   // stable build (heartbeat DNS): the host name cache below
#line 25
  	strcpy(transportName,"IP");
   transportSocket = 0;
   curPort = -1;
}

UDPTransport::~UDPTransport()
{
   // close our socket
   if(transportSocket)
      closesocket(transportSocket);
   WSACleanup();
}

bool UDPTransport::activate(int port)
{
//log_file.log("Activating UDP port %ld",(long)port);
   if(port == curPort || port == 0  && curPort != -1)
   {
//		log_file.log("   IP::activate already active on port %ld",(long)curPort);
      return transportSocket != 0;
   }

   if(transportSocket)
      closesocket(transportSocket);

   transportSocket = 0;
   curPort = -1;

   SOCKET s = socket(PF_INET, SOCK_DGRAM, 0);

   if(s == INVALID_SOCKET)
      return false;

	SOCKADDR_IN addr_in;

	memset((char *)&addr_in, 0, sizeof(SOCKADDR_IN));
	addr_in.sin_family = AF_INET;
	addr_in.sin_addr.s_addr = INADDR_ANY;
	addr_in.sin_port = htons(port);

   DWORD noblock = true;
   int error = 0;

	if(!error)
	   error = bind(s, (PSOCKADDR)&addr_in, sizeof(SOCKADDR_IN));

   if(!error)
      error = ioctlsocket(s, FIONBIO, &noblock);

   // set send and receive buffers to a reasonable amount for a server
   int bufferSize = 32768;
   if(!error)
      error = setsockopt (s, SOL_SOCKET, SO_RCVBUF, (char *) &bufferSize, sizeof(bufferSize));
   if(!error)
      error = setsockopt (s, SOL_SOCKET, SO_SNDBUF, (char *) &bufferSize, sizeof(bufferSize));
   BOOL broadcast = true;
   if(!error)
      error = setsockopt(s, SOL_SOCKET, SO_BROADCAST, (char*)&broadcast, sizeof(BOOL));

   if(!error)
   {
      transportSocket = s;
      curPort = port;
		log_file.log("   activation successful");
      return true;
   }
   else
   {
      closesocket(s);
		log_file.log("   activation failed");
      return false;
   }
}

void UDPTransport::deactivate()
{
}

void UDPTransport::getStringFromAddress(const LPVOID addr, char *nameBuf)
{
   const PSOCKADDR_IN addr_in = (PSOCKADDR_IN)addr;

   if(addr_in->sin_addr.s_addr == htonl(INADDR_BROADCAST))
      sprintf(nameBuf, "IP:Broadcast:%d", ntohs(addr_in->sin_port));
   else
      sprintf(nameBuf, "IP:%d.%d.%d.%d:%d", addr_in->sin_addr.s_net,
         addr_in->sin_addr.s_host, addr_in->sin_addr.s_lh,
         addr_in->sin_addr.s_impno, ntohs(addr_in->sin_port));
}


//------------------------------------------------------------------------------
// stable build (heartbeat DNS): host names are never looked up on the game thread.
//
// Why: getAddressFromString called gethostbyname for every send to a name, on the main thread and with no
// cache.  CSDelegate::sendHeartbeat sends to each $Inet::Master1..n every 120 s (both gates default TRUE), and the
// stock masters (ss1m1..3.masters.dynamix.com) no longer resolve: each lookup ends in a DNS server failure after
// several seconds.  A stock 1.004 dedicated server therefore froze for about 30 s at 2:00, 4:00, ... after start
// (0 CPU, main thread in WS2_32!gethostbyname); every client got no packets, showed the disconnect icon and
// jumped 166-205 m when the server came back (measured on a stock 1.004 dedicated server with a
// client driving).  The same blocking call sat under every client ping, master query and connect by name.
//
// Now: a name is looked up by a short-lived worker thread (CreateThread, as ThreadBase does) and the result is
// kept in a small table by name: a good address for DnsGoodMs (re-resolved in the background after that, the old
// address used meanwhile), a failure for DnsBadMs (then tried again in the background).  The game thread waits
// for a name it has never asked for at most dnsWaitMs (DnsSendWaitMs for sends and pings, DnsConnectWaitMs for a
// connect); a name whose lookup is still running, or failed, gives false at once: the caller skips the send
// exactly as a failed gethostbyname was skipped before, and the heartbeat goes out on a later 120 s round.
// Numeric addresses and "broadcast" never reach this code.  Nothing on the wire changes.
//
// Shutdown: each thread handle is closed as soon as the thread starts (the thread is detached); a worker takes
// its own WSAStartup reference, so ~UDPTransport's WSACleanup cannot pull Winsock from under it, and it touches
// only this file's static table, which lives until the process ends.  The critical section is never deleted for
// the same reason.  A worker still waiting on DNS when the game exits is ended by ExitProcess.

enum { DnsCacheSize = 32, DnsNameMax = 256 };
enum { DnsGoodMs = 10 * 60 * 1000, DnsBadMs = 2 * 60 * 1000 };
enum { DnsSendWaitMs = 250, DnsConnectWaitMs = 1000 };
enum { DnsEmpty = 0, DnsPending, DnsGood, DnsBad };

struct DnsEntry
{
   char  name[DnsNameMax];
   int   state;      // DnsEmpty / DnsPending (first lookup running) / DnsGood / DnsBad
   bool  busy;       // a worker thread owns this entry (never reused while busy)
   DWORD addr;       // network order, valid while state == DnsGood (also kept during a re-resolve)
   DWORD stamp;      // GetTickCount() of the last result
   DWORD lastUse;    // GetTickCount() of the last lookup (choice of the entry to reuse)
};

static DnsEntry dnsCache[DnsCacheSize];
static CRITICAL_SECTION dnsLock;
static bool dnsLockReady = false;
static DWORD dnsWaitMs = DnsSendWaitMs;

static void dnsInit()
{
   // called from the UDPTransport constructor, on the game thread, before any worker exists
   if(!dnsLockReady)
   {
      InitializeCriticalSection(&dnsLock);
      dnsLockReady = true;
   }
}

static DWORD WINAPI dnsWorker(LPVOID param)
{
   DnsEntry *e = (DnsEntry *)param;
   char name[DnsNameMax];

   // the name of a busy entry does not change, but copy it under the lock all the same
   EnterCriticalSection(&dnsLock);
   memcpy(name, e->name, DnsNameMax);
   LeaveCriticalSection(&dnsLock);

   WSADATA wsaData;
   bool wsa = (WSAStartup(0x0101, &wsaData) == 0);
   DWORD addr = 0;
   bool ok = false;
   if(wsa)
   {
      struct hostent *hp = gethostbyname(name);
      if(hp && hp->h_addr_list && hp->h_addr_list[0] && hp->h_length == sizeof(IN_ADDR))
      {
         memcpy(&addr, hp->h_addr_list[0], sizeof(IN_ADDR));
         ok = true;
      }
      WSACleanup();
   }

   EnterCriticalSection(&dnsLock);
   if(ok)
   {
      e->addr = addr;
      e->state = DnsGood;
   }
   else
      e->state = DnsBad;
   e->stamp = GetTickCount();
   e->busy = false;
   LeaveCriticalSection(&dnsLock);
   return 0;
}

// lock held; marks the entry busy and starts its worker
static void dnsStart(DnsEntry *e)
{
   DWORD tid;
   e->busy = true;
   HANDLE h = CreateThread(NULL, 0, dnsWorker, e, 0, &tid);
   if(h)
      CloseHandle(h);
   else
   {
      e->busy = false;
      if(e->state != DnsGood)
         e->state = DnsBad;
      e->stamp = GetTickCount();
   }
}

// The game thread's only way to turn a host name into an address.  true and *out (network order) when an
// address is known; false while the first lookup is running past waitMs, or after a failed lookup.
static bool dnsLookup(const char *name, DWORD *out, DWORD waitMs)
{
   if(!dnsLockReady || strlen(name) >= DnsNameMax)
      return false;

   DWORD now = GetTickCount();
   DnsEntry *e = NULL;
   EnterCriticalSection(&dnsLock);
   for(int i = 0; i < DnsCacheSize && !e; i++)
      if(dnsCache[i].state != DnsEmpty && !stricmp(dnsCache[i].name, name))
         e = &dnsCache[i];

   if(e)
   {
      e->lastUse = now;
      bool ok = false;
      if(e->state == DnsGood)
      {
         *out = e->addr;
         ok = true;
         if(!e->busy && now - e->stamp > DWORD(DnsGoodMs))
            dnsStart(e);                       // refresh in the background, old address meanwhile
      }
      else if(e->state == DnsBad && !e->busy && now - e->stamp > DWORD(DnsBadMs))
         dnsStart(e);                          // try again in the background; this send is skipped
      LeaveCriticalSection(&dnsLock);
      return ok;
   }

   // a new name: take an empty entry, or the least recently used one no worker owns
   for(int i = 0; i < DnsCacheSize; i++)
   {
      DnsEntry *c = &dnsCache[i];
      if(c->busy)
         continue;
      if(c->state == DnsEmpty)
      {
         e = c;
         break;
      }
      if(!e || now - c->lastUse > now - e->lastUse)
         e = c;
   }
   if(!e)
   {
      LeaveCriticalSection(&dnsLock);
      return false;                            // all entries busy: skip, as a failed lookup
   }
   strcpy(e->name, name);
   e->state = DnsPending;
   e->lastUse = now;
   dnsStart(e);
   LeaveCriticalSection(&dnsLock);

   // first lookup of this name: a short bounded wait, so a working DNS answers within this call
   for(;;)
   {
      EnterCriticalSection(&dnsLock);
      int state = e->state;
      DWORD addr = e->addr;
      LeaveCriticalSection(&dnsLock);
      if(state == DnsGood)
      {
         *out = addr;
         return true;
      }
      if(state != DnsPending || GetTickCount() - now >= waitMs)
         return false;
      Sleep(5);
   }
}

#line 116
static DWORD doneTime;

static int __stdcall blockingHook()
{
   if(doneTime < GetTickCount())
      WSACancelBlockingCall();
   return false;
}

bool UDPTransport::translateAddress(const char *src, char *dest, int timeout)
{
   SOCKADDR_IN addr_in;
   bool ret;
   if(timeout)
   {
      doneTime = GetTickCount() + DWORD(timeout);
      WSASetBlockingHook(blockingHook);
   }
   // stable build (heartbeat DNS): a caller's timeout bounds the first lookup of a name, at most 1 s
   dnsWaitMs = (timeout > 0 && timeout < DnsConnectWaitMs) ? DWORD(timeout) : DWORD(timeout ? DnsConnectWaitMs : DnsSendWaitMs);
   bool got = getAddressFromString(src, &addr_in);
   dnsWaitMs = DnsSendWaitMs;
   if(!got)
#line 135
      ret = false;
   else
   {
      getStringFromAddress(&addr_in, dest);
      ret = true;
   }
   if(timeout)
      WSAUnhookBlockingHook();
   return ret;
}

bool UDPTransport::getAddressFromString(const  char *addrString, LPVOID addr)
{
	PSOCKADDR_IN addr_in = (PSOCKADDR_IN)addr;
   char remoteAddr[256];

   if(addrString == NULL)
   	return false;

   // Starsiege accepts only the IP: scheme (the original body has no IPX:/LOOPBACK: arm), and the
   // length test runs before the prefix is skipped.
   if(strnicmp(addrString, "IP:", 3))
      return false;

   if(strlen(addrString) > 255)
      return false;

   addrString += 3;

   strcpy(remoteAddr, addrString);
   char *portString = strchr(remoteAddr, ':');

   if(!portString)
      return false;

   *portString++ = 0;
#line 172

   if(!stricmp(remoteAddr, "broadcast"))
   {
      addr_in->sin_addr.s_addr = htonl(INADDR_BROADCAST);
   }
   else
   {
      addr_in->sin_addr.s_addr = inet_addr(remoteAddr);
      if(addr_in->sin_addr.s_addr == INADDR_NONE)
      {
         // stable build (heartbeat DNS): the name goes through the cache and worker thread
         // above; this thread never calls gethostbyname.
         if(!dnsLookup(remoteAddr, &addr_in->sin_addr.s_addr, dnsWaitMs))
#line 183
            return false;
#line 186
      }
   }
  	addr_in->sin_port = htons(atoi(portString));
   addr_in->sin_family = AF_INET;
   return true;
}

VC *UDPTransport::connect(const char *addrString)
{
   SOCKADDR_IN addr;
   UDPVC *ret;

   // check for a connection already
   if( (ret = (UDPVC *)getVCfromAddress(addrString)) != NULL)
   	return ret;

   log_file.log("Connecting to %s",addrString);
   // stable build (heartbeat DNS): a connect by host name waits at most DnsConnectWaitMs for a name it has
   // never looked up; if DNS is slower the connect fails at once (as a failed lookup did before) while the lookup
   // goes on in the background, and the player's next connect to the same name finds the address in the cache.
   dnsWaitMs = DnsConnectWaitMs;
   bool got = getAddressFromString(addrString, (LPVOID)&addr);
   dnsWaitMs = DnsSendWaitMs;
   if(!got)
#line 204
      return NULL;

   if( !activate(0))
   	return NULL;

   if(addr.sin_addr.s_addr == htonl(INADDR_BROADCAST))
      return NULL;

   char astr[255];
   getStringFromAddress((LPVOID)&addr, astr);

   ret = new UDPVC(&addr, astr, mySession, this);
   VCList.push_back(ret);

   log_file.log("   Connect succesful");
   return ret;
}


void UDPTransport::process()
{
   // when the UDP transport gets a new packet it will:
   // determine if it's a game info packet (second byte high
   // bit set).  If so pass it up through the session as such

   // if it's a game packet, the transport will determine
   // which VC it came from and dispatch to that VC.
   // if there is no VC for that remote address the thread
   // creates one and passes up the join request.

   // first poll the socket to see if there is any data ready...

   DWORD time = GetTickCount();
   char addrBuf[64];
   BYTE recvBuf[MaxHeaderSize + MaxPacketSize];

   for(;;)
   {
      SOCKADDR_IN addr_in;
      int addrlen = sizeof(SOCKADDR_IN);
      SOCKET oldSocket = transportSocket;

      int len = recvfrom(oldSocket, (char*)recvBuf, MaxHeaderSize + MaxPacketSize,
            0, (PSOCKADDR) &addr_in, &addrlen);

		if( len <= 0 )
      {
         break;
      }
      if(gPacketLoss)
      {
         if(plRandom.getInt(0, 100) < gPacketLoss)
            continue;
      }

      // ok, we got a packet...
      // check for a loopback packet (bad person)
      if(addr_in.sin_addr.s_net == 127 &&
            addr_in.sin_addr.s_host == 0 &&
            addr_in.sin_addr.s_lh == 0 &&
            addr_in.sin_addr.s_impno == 1 &&
            ntohs(addr_in.sin_port) == curPort)
         continue;


      BitStream bstream(recvBuf, MaxHeaderSize);

      getStringFromAddress((LPVOID)&addr_in, addrBuf);

      // is it a game info packet?
      if(!bstream.readFlag())
         mySession->onReceive(NULL, addrBuf, recvBuf, len);
      else
      {
         UDPVC *vc;

         if( (vc=(UDPVC *)getVCfromAddress(addrBuf)) == NULL )
            vc = (UDPVC *) connect(addrBuf);
         if(vc)
            vc->receivePacket(recvBuf, len, time);
      }
   }
   Vector<VC *>::iterator vc;
   for(vc = VCList.begin(); vc != VCList.end();)
   {
      if(((UDPVC *) (*vc))->getState() == VC::Unbound)
         deleteVC((UDPVC *) *vc);
      else if(((UDPVC *) (*vc))->protocol->checkTimeout(time))
      {
         ((UDPVC *) (*vc))->protocol->flushNotifies();
         mySession->onConnection(*vc, Session::TimedOut, NULL, 0);
         deleteVC(*vc);
      }
      else
         vc++;
   }
}

Error UDPTransport::send(const char *addrString, BYTE *data, int datalen)
{
	SOCKADDR_IN addr_in;

	if(!getAddressFromString(addrString, (LPVOID)&addr_in))
      return UnsupportedAddressType;

//   log_file.log("UDP::send to %s",addrString);

   if( !activate(0))  // the transport hasn't been activated
   	return TransportFailure;

   if(gPacketLoss)
   {
      if(plRandom.getInt(0, 100) < gPacketLoss)
         return NoError;
   }
   sendto (getSocket(), (char*)data, datalen, 0,
          (PSOCKADDR) &addr_in, sizeof(SOCKADDR_IN) );
   return NoError;
}

UDPVC::UDPVC( PSOCKADDR_IN addr_in, const char *addr_string,
      Session *ssn, Transport *trans) : VC(ssn, trans)
{
   memcpy(&remoteAddress, addr_in, sizeof(SOCKADDR_IN));
   strcpy(addressString, addr_string);

   protocol  = new VCProtocol(mySession,this);
}


BYTE *UDPVC::getDataBuffer()
{
   return packetBuffer + MaxHeaderSize;
}

Error UDPVC::send(BYTE *data, int datalen, DWORD notifyKey, int packetType)
{
   BYTE *send_data;
   int send_len,error;
   BYTE *dataBuffer = getDataBuffer();

   AssertFatal(datalen < MaxPacketSize, "Packet overflow.");
   AssertFatal(datalen == 0 || data, "Bad packet.");

   if(!data)
      data = dataBuffer;
   else if(data != dataBuffer)
   {
      memcpy(dataBuffer, data, datalen);
      data = dataBuffer;
   }


	send_data = protocol->prepare_data_for_send(&send_len, data, datalen,
                                               notifyKey, packetType);

	log_file.log("sending data %lx, len %lx, type %lx",(long)send_data,(long)send_len,(long)packetType);
   if( send_data )
   {
      if(gPacketLoss)
      {
         if(plRandom.getInt(0, 100) < gPacketLoss)
            return NoError;
      }
	   error=sendto (((UDPTransport *) myTransport)->getSocket(), (const char *)send_data, send_len,
               0, (PSOCKADDR) &remoteAddress, sizeof(SOCKADDR_IN) );
      if(error == SOCKET_ERROR)
      {
   		log_file.log("   send error %lx",(long)WSAGetLastError());
	     	return SendError;
      }
      else
	   	return NoError;
   }
   else
   	return SendError;
}


void UDPVC::receivePacket(BYTE *data, int datalen, DWORD recvTime)
{
	protocol->receive(data, datalen, recvTime);
}

UDPVC::~UDPVC()
{
   delete protocol;
}

bool UDPVC::windowFull()
{
	return protocol->windowFull();
}

void UDPVC::accept(BYTE *data, int datalen)
{
   send(data, datalen, 0, AcceptConnect);
}

void UDPVC::reject(BYTE *data, int datalen)
{
   send(data, datalen, 0, RejectConnect);
   deleteVC();
}

void UDPVC::disconnect(BYTE *data, int datalen)
{
   send(data, datalen, 0, Disconnect);
   deleteVC();
}

};
