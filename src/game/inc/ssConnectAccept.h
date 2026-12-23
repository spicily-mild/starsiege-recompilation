#ifndef _SSCONNECTACCEPT_H_
#define _SSCONNECTACCEPT_H_

//
// The original server's reply to an accepted connect -- buildConnectPacket.
//
// ssConnectRequest.h is the request this answers.
//

class BitStream;

// The three content registries the server publishes permissions for.  Each count travels as one
// byte, so 255 is the ceiling -- and the same ceiling appears in the request, for the same reason:
// the permission bitmaps carry no ids, so both ends must already agree on how many entries there
// are and in what order.

// One row of a content-permission run: the registry key and its allowed byte.  The three runs are built into one
// Vector, sorted by key descending (compareIntsDescending) and sent as one bit per row; the client's
// accept (FearCSDelegate::onConnectionAccepted) builds the same rows to find the order to read them in.
struct SSPermissionEntry
{
   Int32 id;
   bool  allowed;                  // the definition's permission flag, copied unchanged

};

int __cdecl compareIntsDescending( const void *first, const void *second );



#endif
