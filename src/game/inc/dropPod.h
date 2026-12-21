//
// dropPod.h -- DropPod, the class Starsiege ghosts under persistent tag 275 (0x113), and
// DropPodParamEvent (event type 0x470), both at the original layout.
//
// Why it exists. `dropPod(0,0,0)` on a original server spawns one of these, the server ghosts it
// to the client as class tag 275, and a client with no transcription for 275 ends the connection.
//
// The original class (every address read out of Starsiege.exe from the function's first byte):
//
//    RTTI descriptor   sizeof 0x134
//    base               SimNetObject (descriptor) -- the only base
//    object
//    constructors (pos, name)  and (start, dest, name)
//    onAdd   onRemove   onDeleteNotify   update
//    processQuery   processEvent   onSimTimerEvent
//    onSimRenderQueryImage   loadShape   getClass
//    packUpdate   unpackUpdate
//
// THE layout. The repair this header specified earlier -- reorder the points, name the two dwords
// two members, an fxRenderImage member, the flag bytes, 0x134 -- is made here, because
// the constructors, onRemove, update and the render query now say what every byte is:
//
//      0x068  destination     the DESTINATION: ctor (pos, name) stores pos; ctor (start, dest, name)
//                         stores dest; the explosion and the vehicle warp land on it
//      0x074  direction   normalise( destination - position ), or the parameter vector
//      0x080  position     the current position: the start, advanced by speed * direction * dt
//      0x08c  targetName  a new char[] copy of the vehicle name, delete[]d by onRemove
//      0x090  target      the vehicle (a SimMovement) the pod carries, found by name in onAdd
//      0x094  image       fxRenderImage, 0x90 bytes (the tree's is 0x90 too)
//      0x124..0x127       four flag bytes (onAdd clears all four)
//      0x128  hasExplicitStart    1 when built with an explicit start; on the wire
//      0x12c, 0x130       manager->getCurrentTime() stamps: update()'s and the animation's
#ifndef _SSDROPPOD_H_
#define _SSDROPPOD_H_

#include <simNetObject.h>
#include <m_point.h>
#include <fxRenderImage.h>

class SimTimerEvent;
struct SimRenderQueryImage;
class SimMovement;

// NOT 0x275 (= 629), which is DropPodParamEvent's destination.
#define DropPodPersTag                 (275)

// The drop-pod parameters.  DropPodParamEvent (0x470) overwrites
// all six (ActionCoordinator); the console's setDropPodParams posts that event.
extern Point3F gDropPodDefaultDirection;     // the fall direction; 0,0,0 on disk
extern float   gSSDropPodStartDistance;
extern float   gSSDropPodSpeed;
extern float   gSSDropPodNearRadius;

class DropPod : public SimNetObject
{
      typedef SimNetObject Parent;

   public:
      DECLARE_PERSISTENT( DropPod );

      Point3F        destination;          // the destination; read(12) -- first on the wire
      Point3F        direction;        // derived in onAdd, never on the wire
      Point3F        position;          // the current position; read(12) -- second on the wire
      char          *targetName;       // copied by the constructors, delete[]d by onRemove
      SimMovement *target;           // original type SimMovement (RTTI)
      fxRenderImage  image;            // 0x90 bytes
      bool           deletePending;    // set by update(); onSimTimerEvent deletes the pod
      bool           imageReady;       // set by the first render query
      bool           arrived;          // set by update() when the pod reaches destination
      bool           landed;           // set by onSimTimerEvent after the landing effects
      bool           hasExplicitStart;         // ONE BIT via readFlag; set = an explicit start
      SimTime        lastUpdateTime;   // update()'s clock
      SimTime        lastAnimTime;     // the animation thread's clock

      DropPod();
      DropPod( const Point3F &pos, const char *name );
      DropPod( const Point3F &start, const Point3F &dest, const char *name );
      ~DropPod();

      // The ghost path.  Neither chains to a parent: the original ones do not -- see the .cpp.
      DWORD packUpdate( Net::GhostManager *gm, DWORD mask, BitStream *stream );
      void  unpackUpdate( Net::GhostManager *gm, BitStream *stream );

      bool onAdd();
      void onRemove();
      void onDeleteNotify( SimObject *object );
      bool processQuery( SimQuery *query );
      bool processEvent( const SimEvent *event );

      void update( bool animate );
      bool onSimTimerEvent( const SimTimerEvent *event );
      bool onSimRenderQueryImage( SimRenderQueryImage *query );
      void loadShape( int shapeTag, TSShapeInstance **ppShape, TSShapeInstance::Thread **ppThread );
};

//---------------------------------------------------------------------------------------------
// DropPodParamEvent -- event type 0x470, sizeof 0x38 (create).
// The six drop-pod parameters on the wire: a Point3F then three floats, no SimEvent base fields.
//
// Registered AT 0x470, as the original static initialiser does (TaggedClass,
// tag 0x470). Inbound it is no longer drained by ssJoinEvents.cpp:
// ssInboundEventSupported admits it and Persistent::create builds it (create: SimEvent's
// base, then vtable and type 0x470, nothing else), and unpack addresses it to object 0x275.
class DropPodParamEvent : public SimEvent
{
   public:
      Point3F direction;
      float   startDistance;
      float   speed;
      float   nearRadius;

      DropPodParamEvent() { type = 0x470; }
      DECLARE_PERSISTENT( DropPodParamEvent );
      virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
      virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};

// The original sizes: DropPod's RTTI descriptor says 0x134; DropPodParamEvent's
// create allocates 0x38.

#endif
