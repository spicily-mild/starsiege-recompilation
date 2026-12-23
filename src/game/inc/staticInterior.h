//
// staticInterior.h -- StaticInterior, recovered from Starsiege.exe.
//
// The fourth persistent class a original .mis needs, and the one that was wrongly struck off the
// list once already: its seven appearances in an early run were misparsed bytes, but with the
// stream correctly synchronised it turns up FIVE times as a genuine record.
//
//    persistent tag   0x0000010c -- a small integer, NOT a fourcc, and tag2 = 0
//    original size     0x4a4, from `push 0x4a4; call operator_new` in the factory
//    constructor, object
//    base             SimInteriorShape, which this tree has at
//                     common/Sim/Inc/simInteriorShape.h:51
//    TaggedClass, its
//
// The base is compatible, checked before writing this.  The original SimInteriorShape::read at
// opens by calling getBoolVariable on the a global string and branching on it; this
// tree's simInteriorShape.cpp:1091 opens with `if (Console->getBoolVariable("SimShapeOldFormat"))`
// and the same two-way split.  Same function, same shape.
//
// Names reflect recovered roles only: onAdd writes the object's decimal id into objectIdString.
// field488 is readCharString storage, but its semantic role is unresolved. The script-command
// members also remain unresolved.
//
#ifndef _STATICINTERIOR_H_
#define _STATICINTERIOR_H_

#include <simInteriorShape.h>
#include <esfObjectTypes.h>

struct SSVehicleStateQuery;
struct SimDamageEvent;

class StaticInterior : public SimInteriorShape
{
   protected:
      typedef SimInteriorShape Parent;

   public:
      DECLARE_PERSISTENT(StaticInterior);

      ~StaticInterior();

      enum { ObjectType = SSStaticInteriorObjectType };
      enum { ObjectIdStringCapacity = 11 };

      bool   scriptFunctionsStale; // ctor 1; set by onAdd (server), cleared by lookupScriptFunctions
      char   objectIdString[ ObjectIdStringCapacity ]; // _itoa(object ID, ..., 10) in onAdd
      char  *field488;      // ctor 0, read with readCharString; semantic role unresolved
      char  *onAddFunction;       // ctor 0; strnew copy of the resolved "structure::onAdd" script function
      char  *onAttackedFunction;  // ctor 0; "structure::onAttacked"
      char  *onEnabledFunction;   // ctor 0; "structure::onEnabled"
      char  *onDisabledFunction;  // ctor 0; "structure::onDisabled"
      char  *onDestroyedFunction; // ctor 0; "structure::onDestroyed"
      bool   sensorVisible;      // ctor 1, set from (byte == 1) at version >= 3
      UInt8  team;      // ctor 0

      StaticInterior();

      // The trigger-script chain between the constructor and shapeFlagsChanged.
      // Each original function is on one StaticInterior and is reached only from its own methods.
      void lookupScriptFunction( const char *suffix, const char *objectName, char **out );
      void lookupScriptFunctions();
      const char *executeTriggerScriptCommand( int argc, char **functionName, ... );

      // The original's StaticInterior carries 0x22060: the base chain's 0x64, this ctor's
      // |0x2000 &~4, and 0x20000 while unparented -- but ONLY when sensorVisible is set (a
      // load of 0x20000 and a conditional subtract, i.e. 0x20000 or 0). Four
      // writers, each by address in staticInterior.cpp.
      bool onAdd();
      void setDamageParent( SimShapeGroupRep *io_pParent );
      void clearDamageParent();
      void shapeFlagsChanged();
      // processQuery: 0x493 -> the local handler, else the base
      // (SimInteriorShape::processQuery). The sensor sweep's per-candidate query.
      bool processQuery( SimQuery *query );
      bool fillMinimalRenderQueryReplyIfEnabled( SSVehicleStateQuery *reply );
      bool processEvent( const SimEvent *event );
      bool onDamageEvent( const SimDamageEvent *event );

      Error read( StreamIO &, int version, int user );
      Error write( StreamIO &, int version, int user );
      void inspectRead( Inspect *inspector );
      void inspectWrite( Inspect *inspector );

      // The ghost path, added. Without this override the ghost manager reaches
      // SimInteriorShape::unpackUpdate and stops FIVE BITS short of the record's end, which
      // desynchronises everything after it in the packet. Transcribed from the original.
      //
      // The pair is the point. An override on ONE side is worse than none on either.
      // unpackUpdate landed here alone on 15:48 and packUpdate did not, so from that link onwards
      // a rebuilt server wrote the parent's record and a rebuilt client read it plus five bits.
      // Measured consequence, from one bring-up: the first StaticInterior ghost (index 50, tag
      // 268) unpacks, the reader is five bits long, the next create flag/index/tag at bit 639
      // comes out as index=89 tag=552 and then index=105 tag=616 -- tags the sender's own
      // gm.ghostTag probe never once wrote -- Persistent::create(616) returns NULL, the ghost
      // manager calls setLastError("Invalid packet."), and the server drops the client. The join
      // handshake then finds an empty client list because removeClient has NULLed the rep's name.
      // Five bits on one side of a vtable pair cost the whole two-client session.
      DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream );
      void  unpackUpdate( Net::GhostManager *gm, BitStream *stream );
};


#endif
