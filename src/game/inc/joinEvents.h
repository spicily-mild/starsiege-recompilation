#ifndef _SSJOINEVENTS_H_
#define _SSJOINEVENTS_H_

//
// The two events a Starsiege client sends right after a server admits it, and the VehicleCreate
// request that spawns its vehicle.
//
//     C2S #4   type 0x461  guaranteed seq 0  addr=(long, 627)  {clientId 2049, 0}
//     C2S #6   type 0x457  guaranteed seq 1  addr=(long, 627)  context 2049, 88-byte payload
//
// SimEvent::pack (Sim/code/simBase.cpp) and the original are the same function, so the
// events need only their own bodies. The selection constructor sets Guaranteed and Ordered separately.

#include <ssEventTypes.h>
#include <simEvDcl.h>
#include <FearDcl.h>

class SimManager;
class BitStream;
namespace Net { class PacketStream; }

// The persist tags are this tree's own (60..62), not the Starsiege type ids, which
// this tree allocates to other events (0x44d, 0x457, 0x461). They need DECLARE_PERSISTENT: without a
// class, getPersistTag() is NULL and writePacket dies.

// The receiver builds the class registered under a tag equal to the sender's event TYPE
// (netEventManager.cpp writes `type - 1024` in 7 bits and reads it back with Persistent::create),
// so each class registers at its original id and sends it in both modes.


//
// The original peer uses 627 for PlayerManager; local destinations use PlayerManagerId.

// ScoreInfoRequestEvent -- pack.  The base addressing, then two 32-bit fields.
// The first is the clientId the connect accept assigned this connection; the second says whether the receiver
// answers with the column headers first (PlayerManager::processEvent 0x461 arm).
class ScoreInfoRequestEvent : public SimEvent
{
  public:
   Int32 clientId;
   Int32 requestKind;              // 0 = full board request (the receiver sends the column headers first), 1 = the poll

   DECLARE_PERSISTENT( ScoreInfoRequestEvent );

   // The default constructor is required: Persistent::TaggedClass<T>::create() does `new T()`.
   // Inline too: the persistent create expands it.
   ScoreInfoRequestEvent()
   {
      clientId = 0;
      requestKind = 0;
      type = ScoreInfoRequestEventType;
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
      address.set( PlayerManagerId, ServerManagerId );
   }
   // Inline, as PlayerManager::requestScoreInfo expands it: the client manager's id and the register argument
   // are stored first, then type 0x461, Guaranteed | Ordered, and the address { 0, 0x273, 0x800 }.
   ScoreInfoRequestEvent( Int32 client, Int32 field )
   {
      clientId = client;
      requestKind  = field;
      type     = ScoreInfoRequestEventType;
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
      address.set( PlayerManagerId, ServerManagerId );
   }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );

   // Required: the base unpack reads only the addressing, while pack wrote eight more bytes, so
   // every later event in the packet would be read from the wrong bit position.
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// PlayerSelectVehicleEvent -- pack.  The base addressing, a 32-bit context, then a
// flagged payload with an eight-bit length.
class PlayerSelectVehicleEvent : public SimEvent
{
  public:
   Int32  payloadLen;              // wire length is 8 bits
   UInt8 *payload;                 // owned, copied from the caller's buffer
   Int32  context;

   // The receiving EventManager stamps SimEvent::sourceManagerId from its PacketStream.

   DECLARE_PERSISTENT( PlayerSelectVehicleEvent );

   PlayerSelectVehicleEvent()                     // required by TaggedClass<T>::create; inline in the factory
   {
      type = PlayerSelectVehicleEventType;
      payloadLen = 0;
      payload = 0;
      context = 0;
      flags.set( SimEvent::Guaranteed );
      flags.set( SimEvent::Ordered );
   }
   PlayerSelectVehicleEvent( Int32 managerId, Int32 ctx, const void *src, Int32 len );
   virtual ~PlayerSelectVehicleEvent() { delete[] payload; }
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// VehicleCreateRequestEvent -- type 0x44c, pack. The event that spawns a vehicle.
//
// The wire form is one byte and no addressing:
//     writeInt( this->[0x20] + 2, 8 )
// The client id comes from the connection, not the wire.
//
// `index` is the event's index member; dispatchGameUiCommand sets it to -2 (a zero byte on the wire).
// What another value selects is not known.
class VehicleCreateRequestEvent : public SimEvent
{
  public:
   Int32 index;
   Int32 senderId;                 // set by unpack from the arriving stream

   DECLARE_PERSISTENT( VehicleCreateRequestEvent );

   // Inline, and type only: original has no standalone constructor. Its create and every
   // construction site store the vtable and type 0x44c and nothing
   // else; index / senderId are assigned by the sites afterwards.
   VehicleCreateRequestEvent() { type = VehicleCreateRequestEventType; }   // required by TaggedClass<T>::create
   // The sender-taking inline form at dispatchGameUiCommand and invokeOnMissionStart: the
   // sender is loaded before the base stores (it is the argument), then type, index = -2, senderId, and the
   // address { 0, 0x273, 0x800 }.  (The site in consoleCallback uses the default form and assigns.)
   VehicleCreateRequestEvent( Int32 sender )
   {
      type     = VehicleCreateRequestEventType;
      index    = -2;
      senderId = sender;
      address.set( PlayerManagerId, ServerManagerId );
   }
   VehicleCreateRequestEvent( Int32 targetId, Int32 idx );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// Registers ssRespawnRemote(), which re-sends that request on the stream the last one went out on.
// A second request reaches the original's scoring path: its 0x44c arm calls notifyPlayerRemoved on
// the vehicle the client already has.
extern "C" void ss_register_spawn_commands( void );

// Consumes one inbound Starsiege event body, by class tag. Events are packed back to back with no
// length, so one that was not read to its end cannot be stepped over.
//   SS_INBOUND_CONSUMED   the body was read to its last bit: carry on with the packet.
//   SS_INBOUND_FAILED     the tag has an arm and the read failed (or no stream): the packet is
//                         lost ("Invalid packet.").
//   SS_INBOUND_NO_CASE    no arm: nothing was consumed; the admission list and Persistent::create
//                         decide (0x46a and 0x470 are dispatched this way).

// The original GhostManager::readPacket refuses a create only when Persistent::create
// returns NULL; there is no ghost-class admission list.

// The aim state: operations 24 and 25 of the controlled-object PSC block, in radians. The heading's
// original source is computeHeadingFromVector( &veh[0x478] ); the pitch's is the float at
// the vehicle's members. This client's control object is a ghost, so reading them back would echo the server.


// The drive state: operations 23 and 26 of the same block, the two six-bit axes, decoded units.
// The server puts axis A through a timed transition into throttleCommand and axis B into
// steerCommand: the herc's throttle and steering. Whether a dedicated server runs that
// locomotion for a client-controlled vehicle is not known.
//
// holdPackets opens the controlled-object block for that many packets. The block is otherwise a
// one-shot gated on a pending fire mask, enough for an aim but not for a drive (which needs
// consecutive packets). It counts down where the block is written; zero (the default) leaves the
// writer as it was; a negative hold is stored as zero.
extern "C" void ssSetPendingDrive( float axisA, float axisB, Int32 holdPackets );
extern "C" void ssGetPendingDrive( float *axisA, float *axisB, Int32 *holdPackets );

// Where this client's controlled block differs from a original one, each behind its own switch;
// defaults (0, 0, 0) leave the wire as it was (the e5 byte is the WeaponArray's charge-bypass flag itself):
//   headingShipped operation 24 forced to the encoder's exact zero code, 32767.
//   flags14        a 14-bit mask, bit 0 = flag 1.  The original client sends 0x0204 (flags 3 and 10).


#endif
