#ifndef _SSACTIONCOORDINATOR_H_
#define _SSACTIONCOORDINATOR_H_

//
// ssActionCoordinator.h -- ActionCoordinator, the client's game-screen coordinator (object 0x275,
// "629: ActionCoordinator" in the original client's listObjects), recovered from Starsiege.exe.
//
// The class, from its rtti descriptor:
//     descriptor  sizeof 0x90  flags CTOR|DTOR|bases|vtabptr|virtdt|RTTI
//     base SimObject at +0, public; typed members Vector<float> and
//     Resource<SimActionMap>.
// NOT PERSISTENT: vtable slot 5 is SimObject's getClassRep.  ONE construction site: the
// client-world builder (a `new` of the object, then
// manager->addObject) -- between the 0x80-byte object and the SimSet 0x271,
// on the manager it then installs as world 2 (SimGame::CLIENT, setWorld).  So the original
// client has object 0x275 from start-up, and eight original call sites dereference
// findHudObject(manager) with no null test (refreshCanvasGeometry's callers).
//
// Overridden: 7 ~ActionCoordinator, 8 processEvent, 13 onAdd, 14
// onRemove, 18 onDeleteNotify. The word after slot 22 is the next
// table's descriptor (FadeEvent), not a slot.
//
// Lifecycle on the original (every caller by xref, tools/ghidra_live.py):
//     activate  ESCSDelegate::onConnectionAccepted, ::playDemo
//     deactivate  ESCSDelegate::simDisconnect, ::onConnectionRejected,
//                             ::onConnectionError, ::onConnectionDropped
//     enterPlayScreen
//                             processEvent's SimMessageEvent message 0 (the SERVER's PlayerManager posts
//                             it to 0x275 at mission start, inc/ssMissionLifecycle.h:188) and
//                             Vehicle::onGroupAdd (the owned herc ghost joins, then
//                             focusCamera("player")).  The second is Vehicle::onGroupAdd
// the first is the server PlayerManager's (a
//                             original server sends it; this tree's server decides it and does not post).
//     returnToPlayScreen  handleUpdateTickEvent, returnFromInputConfig,
//                             handleMapViewMessage
//     onPlayerDestroyed  Vehicle explode, breakIntoPartDebris
//
// Wired, as in the original. The object is built with the client world at start-up (main.cpp,
// the client-world builder), activated and deactivated by FearCSDelegate at
// the six original call sites, and entered into the play screen by Vehicle::onGroupAdd. NO KILL-SWITCH:
// the original readers of findHudObject do not test for null -- the easy camera's fade,
// breakIntoPartDebris's onPlayerDestroyed, onGroupAdd, GuiPauseCtrl::onWake, the camera mount's member
// store, the HUD fade stores -- so a client without object 0x275 is not a configuration the original
// code has. The SS_WIRE_ACTION_COORDINATOR switch (round 53, default off) is removed.
//

#include <FearDcl.h>
#include <ssEventTypes.h>
#include <types.h>
#include <simBase.h>
#include <tVector.h>
#include <resManager.h>

class SimActionMap;
struct SimCameraInfo;

// Object ids the class reads.  Above 512 they identify original objects that have no tree constant;
// below 512 the Sim ranges are shared and the tree's constants are used in the .cpp.
// The ids themselves are named in FearDcl.h (ActionCoordinatorId, HudManagerId, LagIndicatorId ...).
#define SS_AC_HUD_MANAGER_ID       HudManagerId    // retired spelling, still used by projectile.cpp

//---------------------------------------------------------------------------------------------
// The fade. FadeEvent (0x45a) copies exactly these six dwords from its payload (a
// six-dword copy), and refreshCanvasGeometry writes colour and alpha into a SimCameraInfo's
// alphaColor and alphaBlend.  The constructor runs before the coordinator's body
// (an address load and a store of zero, ahead of the Vector constructor): the only
// field it sets is startTime.
class SSAcFade
{
public:
   Int32  mode;                       // 0 none, 1 fade in from colour, else fade out (t^3)
   ColorF color;
   float  startTime;                  // 0 means "start at the next query"
   float  duration;
   SSAcFade() { startTime = 0; }
};

//---------------------------------------------------------------------------------------------
class ActionCoordinator : public SimObject
{
   typedef SimObject Parent;

  public:
   enum Message { MessageEnterPlayScreen = 0, MessageLagCheck = 1 };   // SimMessageEvent::message; the lag check reposts itself
   Int32                  fadeKey;          // a FadeEvent applies only when its key equals this
   SSAcFade               fade;
   float                  chatPenaltyStart; // checkChatFloodLimit's penalty stamp
   Vector<float>          chatTimes;        // recent chat send times
   UInt8                  respawnArmed;     // set by onPlayerDestroyed, consumed by IDACTION_RESPAWN
   Resource<SimActionMap> actionMap;        // "gameActions.sae"
   UInt8                  active;           // activate/deactivate; processEvent answers false while 0
   Int32                  orbitActionMapActive; // 1 while the orbit camera's action map is the one pushed: loadActionMap sets it, the herc and
                                            //        flyer action-map loads clear it; the HUD orbit label picks its text from it
                                            // and IDACTION_ORBIT_CAMERA hands control back to the vehicle only while it is set
                                            // NOT set by the constructor.
   SimObject             *lagSource;        // the CSDelegate the lag timer watches (notify-linked)

   static bool            consoleEnabled;

   ActionCoordinator();
   // ~ActionCoordinator is generated (no vptr store)

   bool processEvent( const SimEvent *event );
   bool onAdd();
   void onRemove() { Parent::onRemove(); }
   void onDeleteNotify( SimObject *object );

   static void setConsoleEnabled( bool enable );
   // Reads one global byte.  Emitted out of line because mapDefaultBindings takes
   // its address.
   static bool isConsoleEnabled() { return consoleEnabled; }
   void clearRespawnArmed();
   Int32 getFadeKey() const { return fadeKey; }
   Int32 getOrbitActionMapActive() const { return orbitActionMapActive; }       // the HUD orbit label
   void activate();
   void deactivate();
   void enterPlayScreen();
   void coordinatorDeleteCameras();
   void coordinatorCreateCameras();
   void returnToPlayScreen();
   // Both original callers pass the vehicle ; the body
   // overwrites it before any read, so the parameter is unused.
   void onPlayerDestroyed( SimObject *vehicle );
   void endDemoPlayback();
   bool dispatchGameUiCommand( const SimEvent *event );
   void mapDefaultBindings();
   void unmapExitBinding();
   void pushActionMap();
   void popActionMap();
   void refreshCanvasGeometry( SimCameraInfo *info );
   bool checkChatFloodLimit();
   // The four fade stores the vehicle tick's fade arm makes (colour, mode, duration, THEN startTime), as one inline.
   void beginFade( ColorF c, Int32 m, float d ) { fade.color = c; fade.mode = m; fade.duration = d; fade.startTime = 0.0f; }
};


//---------------------------------------------------------------------------------------------
// FadeEvent -- the original screen-fade event, registered at 0x45a.: sizeof 0x3c, one base SimEvent
// at +0, destructor; getClass (TaggedClass), slot 6
// pack unpack ~FadeEvent.  The default constructor (create) runs
// SimEvent's, stores the vtable, the fade's startTime = 0 and the type; no flags.  It is inline at its
// poster, the fadeEvent console command (esBasePlugin.cpp, Cmd_fadeEvent).
//
// THE WIRE: writeInt( mode, 2 ) and four 4-byte writes (red, green, blue, duration); the key and the start time are
// NOT sent.  unpack takes the key from the RECEIVER's own ActionCoordinator (findHudObject, no null test), so a
// fade a server posts applies at once on whichever client reads it, and sets the address to 0x275.  No SimEvent
// addressing either way.  ActionCoordinator::processEvent's 0x45a arm applies `fade` when the key matches.

class FadeEvent : public SimEvent
{
  public:
   Int32    key;                    // compared with ActionCoordinator::fadeKey
   SSAcFade fade;                   // six dwords: mode, colour, startTime, duration

   FadeEvent() { type = FadeEventType; }
   DECLARE_PERSISTENT( FadeEvent );
   virtual void pack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
   virtual void unpack( SimManager *manager, Net::PacketStream *ps, BitStream *bstream );
};


// findHudObject: the manager's ActionCoordinator, manager->findObject( 0x275 ) cast to its class.  Callers use the result as
// the coordinator directly.  Inline, so the one original body keeps one rebuild body.
ActionCoordinator *findHudObject( SimManager *manager );

#endif
