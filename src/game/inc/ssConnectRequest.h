#ifndef _SSCONNECTREQUEST_H_
#define _SSCONNECTREQUEST_H_

//
// The client half of the Starsiege connect handshake -- the payload ESCSDelegate::simConnect puts
// in a RequestConnect packet.  ssConnectAdmission.h is the server half that reads it.
//
// Original, 888 bytes, named `updateObject` by
//

class BitStream;

// Writes the request into `bstream` in the original field order and returns the number of bytes
// written, or -1 if the caller is a server (the original writer refuses outright in that case, which
// is the mirror of the server's first admission check).



//=============================================================================================
// loadVehicleDefinition and its two helpers.
//=============================================================================================
class SimManager;
namespace Persistent { class Base; }
class StreamIO;
class Vehicle;

// Persistent::Base::load( stream, &err ), accepted only as a Vehicle with err == 0;
// anything else is deleted and NULL answers.
Persistent::Base *loadPersistentChecked(StreamIO &stream);
// the same over a MemRWStream( size, memory ).
Persistent::Base *loadPersistentFromMemory(unsigned long size, void *memory);
// "vehicles\<name>", then "training\<name>", then the manager's ResourceManager.  The third path
// asks lock() for "training\<name>" and getSize() for the bare name, as in the original.
Vehicle *loadVehicleDefinition(const char *name, SimManager *manager);


extern "C" void ss_register_connect_request_commands( void );

#endif
