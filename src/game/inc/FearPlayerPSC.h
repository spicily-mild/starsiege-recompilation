#ifndef _FEARPLAYERPSC_H_
#define _FEARPLAYERPSC_H_

#include "netPacketStream.h"
#include "PlayerManager.h"

#ifdef SS_BORLANDC
#pragma option -w-inl
#endif

#ifdef _MSC_VER
#endif

class SimActionEvent;
class CMDConsole;

class SimActionMap;
class Vehicle;
class DummyScopeObject;
class ChatEvent;

enum RecorderConnectionClass       // connectionClass: what the recording follows (the control object or one of the named cameras)
{
   RecorderNone = 0,
   RecorderControlObject = 4,
   RecorderOrbitCamera = 5,
   RecorderEasyCamera = 6,
   RecorderFlyCamera = 7,
   RecorderSplineCamera = 8,
   RecorderEditCamera = 10
};

class PlayerPacketStreamClient : public Net::PacketStreamClient
{
private:
   typedef Net::PacketStreamClient Parent;

   // The original fields.  This is PlayerPacketStreamClient (sizeof 0x94, base
   // PacketStreamClient = SimObject 0x4c + owner), and nothing else: the Tribes members that used to follow it
   // (fov, GUI mode, visibility bits, target names, the GameBase control object) had no original counterpart and no live
   // writer, and are gone (r427f).  Constructor, onAdd, onDeleteNotify, the packet slots and the recorder use them.
   //                                                      offset  original use
   SimObject *scopeObject;           // server: the DummyScopeObject onAdd builds; client: 0
   bool       isServer;
   bool       camerasBound;          // set by bindCameras, cleared by a camera's delete
   SimObject *orbitCamera;
   SimObject *flyCamera;
   SimObject *easyCamera;
   SimObject *editCamera;
   SimObject *splineCamera;

   // --- the starsiege control object ---------------------------------------------------------
   //
   // The original vehicle this tree recovers -- SSHercObject, whose lineage is SimContainer -> SSSimMovement ->
   // Vehicle -- is not a GameBase (the Tribes hierarchy shares a name and not a layout), so the slot
   // is a Vehicle*.  The three writers below are all the writers
   // to the control object slot in the image:
   //     The constructor, null
   //     SetControlObject   -> ssSetControlObject
   //     OnDeleteNotify     -> the clear inside PlayerPacketStreamClient::onDeleteNotify
   Vehicle *controlObject;   // the controlled Vehicle: packed and unpacked through its virtuals

   // The original scope position (three floats; the constructor zeroes it).
   // writePacket copies the control object's transform.p here and sends it in the
   // tail as three 16-bit ints >> 2; readPacket stores the received tail here.
   Point3F    scopePos;

   Int32      connectionClass;       // the recorder's connection class; demo tag 3 sets it
   Int32      recordHeaderPos;       // stream position of the recording's time header (-1)
   bool       playbackOver;
   bool       demoRecordPending;     // ctor 1; updateDemoRecording clears it
   // The original stream time base (a float).  The constructor sets -1.0f,
   // ESCSDelegate::onConnectionAccepted stores the manager's current
   // time into it, recorder tag 1 latches it,
   // and the recorder's two writers read it: notifyRecordOver and
   // writeRecorderStreamEntry write "current time minus it" into the recording header.
   float      streamTimeBase;
   float      streamEndTime;         // tag 1: end offset + time base; NOT stored by the constructor
   Int32      timeoutEventId;        // the RecordingTimeoutEvent id processEvent waits for
   // sizeof: 0x94, the original class.

public:
   PlayerPacketStreamClient(bool in_isServer);
   ~PlayerPacketStreamClient() {}   // vptr =, ~SimObject, operator delete when flags & 1; touches no global

   // The original PlayerPacketStreamClient's four packet slots:
   //     packetDropped     writePacket
   //     packetReceived    readPacket
   // The PSC is one-way: a client writes (the server writes nothing) and the server reads.
   void packetDropped(DWORD key);
   void packetReceived(DWORD key);
   bool writePacket(BitStream *bstream, DWORD &key);
   void readPacket(BitStream *bstream, DWORD time);
   void onDeleteNotify(SimObject *obj);
   void recordChatEventToDemo( const ChatEvent *event );

   // PlayerPacketStreamClient::setControlObject -- the original one, 21 instructions:
   //     if( controlObject ) clearNotify( this, controlObject );
   //     controlObject = obj;
   //     deleteNotify( this, obj );
   Vehicle *ssGetControlObject() const { return controlObject; }
   // The constructor's server flag: Vehicle::onAdd tests it.
   bool ssIsServer() const { return isServer; }
   // The client plays a demo back: `!isServer && owner->streamMode == PlaybackMode`.
   // handleInGameCommand's MAP_VIEW arm tests it as an inline member: `this` stays in a
   // register and the bool result goes through a frame slot.
   bool ssIsPlaybackView() const { return !isServer && const_cast<PlayerPacketStreamClient *>(this)->getOwner()->getStreamMode() == Net::PacketStream::PlaybackMode; }
   // The client records a demo that has not started yet (the record console command).
   bool ssIsRecordPending() const { return !isServer && const_cast<PlayerPacketStreamClient *>(this)->getOwner()->getStreamMode() == Net::PacketStream::RecordMode && demoRecordPending; }
   void ssSetControlObject( Vehicle *obj );

   // The scope position, read by DummyScopeObject::buildScopeAndCameraInfo.
   const Point3F &ssGetScopePos() const { return scopePos; }

   bool onAdd();
   void onRemove();

   // The original processEvent handles three events -- 0x40a, 0x459, 0x46d -- and hands everything
   // else to PacketStreamClient::processEvent.  The camera query (SimCameraSet) and the
   // Tribes action events are not the PSC's in the image.
   bool processEvent(const SimEvent *event);
   void endRecordingWithoutReader();      // processRecorderStream's arm for a missing camera or control object

   // Plays back a recording's stream.
   void processRecorderStream(StreamIO *sio, DWORD time);
   // A virtual: one byte store, a flag set to 1.
   void notifyPlaybackOver();
   // A virtual: the recording's footer.
   void notifyRecordOver();
   // Starts a recording: the version record and the time header (called from
   // FearCSDelegate::addStreamClients).
   void updateDemoRecording();
   // stable build: the connection's protocol version as a tag-only record.
   void recordNetVersion(UInt32 version);
#line 133

   // shouldRecordEventToStream.
   bool recordTickToStream(const SimEvent *event);
   // seekOrEndPlayback, the 0x459 arm.
   bool seekOrEndPlayback(const SimEvent *event);
   // Binds the five cameras by name once.
   void bindCameras();
   // The slot a recorder connection class selects.
   SimObject *getCameraTargetForMode();
   // Stores the free-camera flag; clearing it re-mounts the recorded target on the HUD control.
   void setFreeCameraFlagAndRestoreView( bool freeCamera );
   // The connection class an object gets (the control object 4, orbit 5, easy 6, edit 10,
   // spline 8, fly 7, else 0).
   Int32 classifyRecordingConnection(SimObject *obj);
   // writeRecorderStreamEntry: a tag-3 record naming a new camera target.
   void writeRecorderStreamEntry(SimObject *target, SimObject *ghostObject);

   // The recorder's demo fields (ssRecordArms.cpp's tags 1 and 3).
   float ssGetStreamTimeBase() const { return streamTimeBase; }
   void  ssSetStreamTimeBase( float t ) { streamTimeBase = t; }
   bool  ssIsDemoRecordPending() const { return demoRecordPending; }

   StreamIO * recordPacketEvent( SimObject *object );
   void recordArmsExecCompanionScript();
   void cacheFrameTimeSeconds();
};

// PlayerPacketStreamClient: allocated by FearCSDelegate::addStreamClients with `push 0x94`.


#endif
