#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssChatFlood.h> // the three chat posters follow the series
#include <grdFile.h>
#include "FearPlayerPSC.h"

#include "netGhostManager.h"
#include <simGame.h>
#include <simPreLoadManager.h>

#include <recordingEvents.h>
#include <ssActionCoordinator.h>
#include <simCameraEasy.h>
#include <ssHudManager.h>
#include <simCameraOrbit.h>
#include <simCameraFly.h>
#include <simCameraSpline.h>
#include "editCamera.h"
#include <dummyScopeObject.h>
#include <forceScopeHandler.h>
#include <oneShotScoper.h>
#include <ssVehiclePack.h>
#include <herc.h>
#include <chatScheduler.h>
#include <ssCampaignSquadState.h>

extern OneShotScoperList gOneShotScopers;   // oneShotScoper.cpp

// The control object's vehicle block: writePacket and readPacket call the vehicle's virtual pack and unpack
// routines (for the Herc, its own vehicle-state routines).
//----------------------------------------------------------------------------
bool gSSFreeCameraFlag = false;



//---------------------------------------------------------------------------






//---------------------------------------------------------------------------------------------
// cacheFrameTimeSeconds -- a PlayerPacketStreamClient member:
// The frame-time global has only one reference, this store: a write-only
// global, kept here under its own name.
//---------------------------------------------------------------------------------------------
float gSSPscUpdateDelaySeconds = 0.01f;













// The record tags the recorder writes in front of each PlayerPacketStreamClient entry.  Tag 0 and tag 8 are
// accepted and ignored; tags above 9 fall out of the switch unread.
enum RecorderTag
{
   RecorderTagVersion      = 1,    // version text, then the recording's start and end times
   RecorderTagSignOff      = 2,    // playback is over
   RecorderTagCamera       = 3,    // camera mode and the ghost it follows
   RecorderTagClientRecord = 4,    // the control object's own record
   RecorderTagOrbitCamera  = 5,
   RecorderTagEasyCamera   = 6,
   RecorderTagFlyCamera    = 7,
   RecorderTagChat         = 9,
   // stable build: the network protocol version the recording was made with (the
   // ghost manager's remoteVersion, 0 = 1.000-1.003 records, 4 = 1.004's vehicle records) in the low 7 bits
   // of a tag-only record.  Stock players (1.000 0x41a0c8, 1.003, 1.004 0x41c7b0: `cmp eax,9; ja` to the
   // epilogue) read the tag byte and nothing else, so they skip it and stay in step.
   RecorderTagNetVersion   = 0x80
#line 76
};

extern const char ssGameVersion[];
extern Int32 g_ssVersionNumber;   // stable build: for the playback log line
#line 79

// The original no-reader arm: with no camera (or control object) bound it asks the object at the server
// manager's id to end its recording, which is a no-op while playing back.  Nothing is consumed.
inline void PlayerPacketStreamClient::endRecordingWithoutReader()
{
   ((Net::PacketStream *) manager->findObject(ServerManagerId))->endRecording();
}





// updateDemoRecording's tail: the original code evaluates the manager, the id and the deadline into temporaries,
// then builds, addresses and posts the RecordingTimeoutEvent.
static inline void postRecordingTimeout(SimManager *mgr, Int32 id, float when)
{
   RecordingTimeoutEvent *ev = new RecordingTimeoutEvent(id, when, (SimObjectId) PlayerPSCId);
   mgr->postEvent(ev, false);
}








//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::PlayerPacketStreamClient -- ONLY its stores:
// the PlayerPSCId, the isServer flag and the camera, recording and playback fields.  It does not store the
// scope object (onAdd
// sets it on a server), the camera pointers (bindCameras sets them) or the recording-stop id.  The PSC is
// found through the
// manager, findObject( PlayerPSCId ); there are no console variables, fov statics or global psc pointer.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041ac34 PlayerPacketStreamClient::PlayerPacketStreamClient
PlayerPacketStreamClient::PlayerPacketStreamClient(bool in_isServer)
{
   id = PlayerPSCId;
   isServer = in_isServer;
   controlObject = NULL;
   connectionClass = 0;
   camerasBound = false;
   recordHeaderPos = -1;
   streamTimeBase = -1.0f;
   playbackOver = false;
   demoRecordPending = true;
   timeoutEventId = 0;
   scopePos.set( 0.0f, 0.0f, 0.0f );
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::setControlObject.
// It writes the control-object field, the same one PlayerPacketStreamClient::packUpdate tests to decide whether a
// controlled object packs itself, and the same one the server's unpackUpdate
// requires to be non-null before it will read the block.
//
// It calls deleteNotify unconditionally, on a null obj as readily as on a real
// one (the only callers pass a live vehicle), and so does this transcription.
//
//@WRITTEN 0x0041acac PlayerPacketStreamClient::ssSetControlObject
void PlayerPacketStreamClient::ssSetControlObject(Vehicle *obj)
{
   if(controlObject)
      clearNotify(controlObject);
   controlObject = obj;
   deleteNotify(controlObject);
}

// PlayerPacketStreamClient::packetDropped / packetReceived -- the original slots, one `ret` each
// WritePacket queues no key, so nothing is owed back.
//@WRITTEN 0x0041acd4 PlayerPacketStreamClient::packetDropped
void PlayerPacketStreamClient::packetDropped(DWORD)
{
}

//@WRITTEN 0x0041acd8 PlayerPacketStreamClient::packetReceived
void PlayerPacketStreamClient::packetReceived(DWORD)
{
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::writePacket.
// THE PSC IS ONE-WAY: a server PSC writes nothing and answers true; a client
// PSC writes its control object's vehicle block and the scope tail:
// A server returns true at once.  Otherwise the control object's vehicle block is written through its virtual,
// then the control object's position is copied into the PSC.  A SimObjectTransformQuery is built on the
// stack and the camera mode selects
// which bound camera answers it (orbit, easy, fly, spline or edit camera; the vehicle mode and out-of-range
// modes use none);
// if a camera answered, its position is used instead.  The scope position is written as three 16-bit values,
// all three converted before the first write.
// Gone with the Tribes layout: the gui mode, scores, move acks, ghost index, inventory, shopping,
// commander and sensor blocks (server) and the fov, move list and target carrier (client).  None
// is in this body; the PSC sends no key, so packetDropped/packetReceived have nothing to do.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041acdc PlayerPacketStreamClient::writePacket
bool PlayerPacketStreamClient::writePacket(BitStream *bstream, DWORD &)
{
   if(!isServer)
   {
      if(bstream->writeFlag(controlObject != 0))
      {
         controlObject->packVehicleState(bstream);
         scopePos = controlObject->getTransform().p;
      }

      SimObjectTransformQuery query;
      bool cameraOk = true;
      switch(connectionClass)
      {
         case RecorderOrbitCamera:
            orbitCamera->processQuery(&query);
            break;
         case RecorderEasyCamera:
            easyCamera->processQuery(&query);
            break;
         case RecorderEditCamera:
            editCamera->processQuery(&query);
            break;
         case RecorderFlyCamera:
            flyCamera->processQuery(&query);
            break;
         case RecorderSplineCamera:
            splineCamera->processQuery(&query);
            break;
         default:                                                       // 9 and out of range
            cameraOk = false;
            break;
      }

      if(cameraOk)
      {
         scopePos = query.tmat.p;
      }

      if(bstream->writeFlag(controlObject == 0 || cameraOk))
      {
         Int32 x = (Int32) scopePos.x;
         Int32 y = (Int32) scopePos.y;
         Int32 z = (Int32) scopePos.z;
         x >>= 2;
         y >>= 2;
         z >>= 2;
         bstream->writeSignedInt(x, 16);
         bstream->writeSignedInt(y, 16);
         bstream->writeSignedInt(z, 16);
      }
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::readPacket -- the exact reader of
// writePacket above.  A client PSC reads nothing.  Arms:
// A set flag with a control object: its vehicle block is read through the virtual, then setScopeObject( gm,
// control object ).
// A set flag with a null control object reads no vehicle block: reproduced.
// Then a second flag: three readSignedInt(16) << 2 become the scope position, then setScopeObject( gm,
// scope object ).
// Tribes' shape: the whole reader inside `if(isServer)`, the vehicle test nested in the flag's if, gm
// used at both setScopeObject calls.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041ae38 PlayerPacketStreamClient::readPacket
void PlayerPacketStreamClient::readPacket(BitStream *bstream, DWORD)
{
   if(isServer)
   {
      Net::GhostManager *gm = getOwner()->getGhostManager();
      if(bstream->readFlag())
      {
         if(controlObject)
         {
            controlObject->unpackVehicleState(bstream);
            gm->setScopeObject((SimNetObject *) controlObject);
         }
      }
      if(bstream->readFlag())
      {
         Int32 x = bstream->readSignedInt(16);
         Int32 y = bstream->readSignedInt(16);
         Int32 z = bstream->readSignedInt(16);
         scopePos.set((float) (x << 2), (float) (y << 2), (float) (z << 2));
         gm->setScopeObject((SimNetObject *) scopeObject);
      }
   }
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::onDeleteNotify.  Every arm:
// With the easy camera bound and playback not yet over, the camera is frozen where the control
// object died: a SimObjectTransformEvent carrying the object's transform
// is handed straight to the easy camera's processEvent, then
// evaluate( "focusCamera(easyCamera);" ); in every case the control object is cleared.
// A deleted camera object clears its slot, then the bound flag (rebind).
// The parent is NOT called (this override never reaches SimObject::onDeleteNotify).
// It is also the third and last writer of the control object (FearPlayerPSC.h).
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041af70 PlayerPacketStreamClient::onDeleteNotify
void PlayerPacketStreamClient::onDeleteNotify(SimObject *obj)
{
   if(!obj)
      return;

   if(obj == controlObject)
   {
      if(ssIsPlaybackView()
         && easyCamera
         && !playbackOver)
      {
         SimObjectTransformEvent event;
         event.tmat = controlObject->transform;
         easyCamera->processEvent(&event);
         Console->evaluate("focusCamera(easyCamera);", true, 0, 0);
      }
      controlObject = NULL;
      return;
   }

   if(obj == scopeObject)
   {
      scopeObject = NULL;
      return;
   }

   if(obj == orbitCamera)
      orbitCamera = NULL;
   else if(obj == flyCamera)
      flyCamera = NULL;
   else if(obj == editCamera)
      editCamera = NULL;
   else if(obj == easyCamera)
      easyCamera = NULL;
   else if(obj == splineCamera)
      splineCamera = NULL;
   camerasBound = false;
}

//@WRITTEN 0x0041b08c PlayerPacketStreamClient::notifyPlaybackOver
void PlayerPacketStreamClient::notifyPlaybackOver()
{
   playbackOver = true;
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::onRemove.  Playback completion is deliberately deferred
// until removal: notifyPlaybackOver sets its flag, PacketStream deletes its clients, and this method
// chooses the next shell screen from campaign state.  The New Game path reaches this sequence on
// Escape (endPlayback -> notifyPlaybackOver).
//---------------------------------------------------------------------------------------------
inline ChatScheduler *ChatScheduler::find( SimManager *manager )
{
   return static_cast<ChatScheduler *>( manager->findObject( ChatSchedulerId ) );
}

//@WRITTEN 0x0041b094 PlayerPacketStreamClient::onRemove
void PlayerPacketStreamClient::onRemove()
{
   ChatScheduler *chat = ChatScheduler::find( manager );
   if( chat )
      chat->stopAndReleaseAllSounds();

   if( playbackOver )
   {
      Console->evaluate( "GoToShellRes();", true, 0, 0 );
      Console->evaluate( "cdAudioFadeStop();", true, 0, 0 );
      SimGui::Canvas *canvas =
         static_cast<SimGui::Canvas *>( manager->findObject( "simCanvas" ) );

      if( gCampaignRoster.saveGameLoaded )
      {
         if( Console->getBoolVariable( "$Gui::playingPreDebriefCin", false ) )
            canvas->onMessage( 0, IDGUI_DEBRIEF );                         // IDGUI_DEBRIEF
         else
            canvas->onMessage( 0, gCampaignRoster.campaign->scrambleNextMission
                                  ? IDGUI_SCRAMBLE                         // IDGUI_SCRAMBLE
                                  : IDGUI_SP_MAIN );                       // IDGUI_SP_MAIN
      }
      else
         canvas->onMessage( 0, IDGUI_REC_PLAYER );                            // IDGUI_REC_PLAYER
   }

   if( scopeObject )
      manager->deleteObject( scopeObject );
   Parent::onRemove();
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::onAdd.  Every arm:
// The parent onAdd returning false returns false.
// CLIENT: addToSet( 12, the timer set ); the HUD object's counter is incremented, the
// ActionCoordinator's fade key, no null test.  No id yet: manager->assignId( this ).
// SERVER: the scope object -- `new DummyScopeObject`, stored as the scope object, added to the manager and
// deleteNotify'd.
// CLIENT: the manager's SimPreLoadManager object (id 0x30), when there is one, is removed
// and deleted (flag 3) and a fresh SimPreLoadManager is added; the scope object = 0.
// The Tribes onAdd added the psc to the camera set, loaded player.sae and pushed it on the action
// handler: none of that is here; the Herc pushes its own map.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b188 PlayerPacketStreamClient::onAdd
bool PlayerPacketStreamClient::onAdd()
{
   if(!Parent::onAdd())
      return false;

   if(!isServer)
   {
      addToSet(SimTimerSetId);
      findHudObject(manager)->fadeKey++;
   }

   if(!getId())
      manager->assignId(this);

   if(isServer)
   {
      scopeObject = new DummyScopeObject(this);
      manager->addObject(scopeObject);
      deleteNotify(scopeObject);
   }
   else
   {
      SimPreLoadManager *preLoad = SimPreLoadManager::get(manager);
      if(preLoad)
      {
         manager->unregisterObject(preLoad);
         delete preLoad;
      }
      preLoad = new SimPreLoadManager;
      manager->addObject(preLoad);
      scopeObject = NULL;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::seekOrEndPlayback -- the recording-marker arm.  A
// RecordingMarkerEvent whose mode is 0: a time past the recording's end
// ends playback -- manager->findObject( 0x800 )->endPlayback() -- and any other time
// seeks the game clock: SimGame::get()->setTime( (double) time ).  Any other mode does nothing.
// Always answers true.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b29c PlayerPacketStreamClient::seekOrEndPlayback
bool PlayerPacketStreamClient::seekOrEndPlayback(const SimEvent *event)
{
   switch(((const RecordingMarkerEvent *) event)->mode)
   {
      case 0:
      {
         const float t = ((const RecordingMarkerEvent *) event)->time;
         if(t > streamEndTime)
         {
            Net::PacketStream *stream = (Net::PacketStream *) manager->findObject(0x800);
            stream->endPlayback();
         }
         else
            SimGame::get()->setTime((double) t);
         break;
      }
      case 1:
         break;
      default:
         break;
   }
   return true;
}

// PlayerPacketStreamClient::processEvent.  Three events and the parent:
//     0x40a SimTimerEvent       -> recordTickToStream, its answer returned
//     0x459 RecordingMarkerEvent -> seekOrEndPlayback, its answer returned
// 0x46d RecordingTimeoutEvent -> when the event's id matches the id updateDemoRecording posted
// with: manager->findObject( 0x800 )->endRecording(); then falls to the parent
//     anything else             -> PacketStreamClient::processEvent
// The Tribes arms (SimActionEvent, the focus events, TargetNameEvent) are not the image's.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b2ec PlayerPacketStreamClient::processEvent
bool PlayerPacketStreamClient::processEvent(const SimEvent *event)
{
   switch(event->type)
   {
      case SimTimerEventType:                                        // 0x40a
         return recordTickToStream(event);
      case RecordingMarkerEventType:                                 // 0x459
         return seekOrEndPlayback(event);
      case RecordingTimeoutEventType:                                // 0x46d
         {
            const RecordingTimeoutEvent *timeout = (const RecordingTimeoutEvent *) event;
            if(timeout->id == timeoutEventId)
               ((Net::PacketStream *) manager->findObject(0x800))->endRecording();
         }
         break;
   }
   return Parent::processEvent(event);
}

// The Tribes-era two-arm reader is not Starsiege's.  It read a `flag` byte and then either an
// action or a whole PlayerMove; PlayerPacketStreamClient::processRecorderStream has TEN arms with a
// different payload in every one, and a PlayerMove appears in none of them.
// Running the Tribes-era body over a Starsiege .rec
// desynchronises on the first record -- and a desync in a byte-framed log is not an error, it is a
// playback that keeps going and shows the wrong thing.
//
// A straight swap, not an addition: both bodies read the same stream, so calling both would consume
// twice.  If the tree's own Tribes demo path is ever wanted back, gate on Net::PacketStream's file
// rather than calling both.
//
// Six of the ten arms are transcribed (tags 0,1,2,3,4,8) with their exact consumed-byte counts; the
// other four (5,6,7,9) consume nothing and stop playback naming the tag byte and the file offset.
//@WRITTEN 0x0041b350 PlayerPacketStreamClient::processRecorderStream
void PlayerPacketStreamClient::processRecorderStream(StreamIO *sio, DWORD /*time*/)
{
   UInt8 tag;
   sio->read(&tag);
   switch(tag)
   {
      case RecorderTagCamera:
      {
         UInt8 cameraMode;
         Int32 ghostIndex;
         sio->read(&cameraMode);
         connectionClass = cameraMode;
         sio->read(&ghostIndex);
         SimObject *ghostObject = 0;
         if(ghostIndex)
         {
            Net::GhostManager *ghosts = (Net::GhostManager *) manager->findObject(GhostManagerId);
            ghostObject = ghosts->resolveGhost(ghostIndex);
         }
         if(!gSSFreeCameraFlag)
         {
            SimObject *target = getCameraTargetForMode();
            SimGui::TSControl *view = (SimGui::TSControl *) manager->findObject(SimGui::HudManagerObjectId);
            if (view)   // stable build: the play screen may not be the one on show
               view->setObject(target, ghostObject);
#line 512
         }
         break;
      }

      case RecorderTagVersion:
      {
         UInt8 length;
         bool playOldRecordings;
         float startTime;
         float endTime;
         char version[256];
         sio->read(&length);
         sio->read(length, version);
         version[length] = 0;
         playOldRecordings = Console->getBoolVariable("$playOldRecording", false);
         if(strcmp(version, ssGameVersion) != 0 && !playOldRecordings)
         {
            Console->printf("obsolete recording (%s, current is %s)", version, ssGameVersion);
            getOwner()->endPlayback();
            return;
         }
         streamTimeBase = manager->getCurrentTime();
         sio->read(&startTime);
         sio->read(&endTime);
         startTime += streamTimeBase;
         streamEndTime = endTime + streamTimeBase;
         recordArmsExecCompanionScript();
         SimGame::get()->setTime(startTime);
         SimGame::isPlayback = true;
         break;
      }

      case RecorderTagSignOff:
         SimGame::isPlayback = false;
         break;

      case RecorderTagClientRecord:
         if(controlObject)
            controlObject->unpackClientMessage(sio);
         else
            endRecordingWithoutReader();
         break;

      case RecorderTagOrbitCamera:
         if(orbitCamera)
            static_cast<SimCameraOrbit *>(orbitCamera)->readDemoRecord(sio);
         else
            endRecordingWithoutReader();
         break;

      case RecorderTagEasyCamera:
         if(easyCamera)
            static_cast<SimCameraEasy *>(easyCamera)->readDemoRecord(sio);
         else
            endRecordingWithoutReader();
         break;

      case RecorderTagFlyCamera:
         if(flyCamera)
            static_cast<SimCameraFly *>(flyCamera)->readDemoRecord(sio);
         else
            endRecordingWithoutReader();
         break;

      case RecorderTagChat:
      {
         ChatEvent *event = new ChatEvent;
         event->unpackDemoRecord(sio);
         ChatScheduler::find(manager)->scheduleChatEvent(event);
         break;
      }

#if STARSIEGE_VERSION >= 1004
      default:
         // stable build: a version record (RecorderTagNetVersion) sets the protocol
         // version the ghost packets are read with; it overrides the $playRecordingVersion that playDemo
         // assumed for files without one.  Every other unknown tag is skipped as before.
         if(tag & RecorderTagNetVersion)
         {
            const UInt32 version = tag & ~RecorderTagNetVersion;
            Net::GhostManager *ghosts = (Net::GhostManager *) manager->findObject(GhostManagerId);
            if(ghosts)
               ghosts->setRemoteVersion(version);
            Console->printf("Playback: recording made with protocol version %d (this game: %d)", version,
               (int) g_ssVersionNumber);
         }
         break;
#endif
#line 583
   }
}

// stable build: records the protocol version of the connection (the version the
// server sends its ghost packets in) as a tag-only record, so that playback reads them the same way.  Called
// by ESCSDelegate::onConnectionAccepted once the server's version is known; a no-op unless recording.
void PlayerPacketStreamClient::recordNetVersion(UInt32 version)
{
   if(isServer || owner->getStreamMode() != Net::PacketStream::RecordMode || !demoRecordPending)
      return;
   if(version > 0x7F)
      version = 0x7F;
   StreamIO *stream = owner->getRecorderStream(this, 0xFFFFFFFF);
   UInt8 tag = (UInt8) (RecorderTagNetVersion | version);
   stream->write(1, &tag);
#line 584
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::recordTickToStream -- the SimTimerEvent arm.  It answers true on every path
// and records a camera frame:
// A server, any stream mode but Record, or a clear recording flag -> true.
// Camera mode 0 or 4 (nothing to record: no camera, or the vehicle) -> true.
// Otherwise bind the cameras once; stream = owner->getRecorderStream( this, -1 );
// write( 1, camera mode ) -- the connection class as a tag -- then by class: the orbit, easy or fly camera
// writes its own state; the others write nothing.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b624 PlayerPacketStreamClient::recordTickToStream
bool PlayerPacketStreamClient::recordTickToStream(const SimEvent *)
{
   if(isServer
      || owner->getStreamMode() != Net::PacketStream::RecordMode
      || !demoRecordPending)
      return true;

   if(connectionClass == RecorderNone || connectionClass == RecorderControlObject)
      return true;

   if(!camerasBound)
      bindCameras();

   StreamIO *sio = owner->getRecorderStream(this, 0xFFFFFFFF);
   UInt8 tag = (UInt8) connectionClass;
   sio->write(1, &tag);

   switch(connectionClass)
   {
      case RecorderOrbitCamera:
         ((SimCameraOrbit *) orbitCamera)->writeDemoState(sio);
         break;
      case RecorderEasyCamera:
         ((SimCameraEasy *) easyCamera)->writeDemoState(sio);
         break;
      case RecorderFlyCamera:
         ((SimCameraFly *) flyCamera)->recordCameraPathToDemo(sio);
         break;
      case RecorderSplineCamera:
         break;
   }
   return true;
}

//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b6cc PlayerPacketStreamClient::recordChatEventToDemo
void PlayerPacketStreamClient::recordChatEventToDemo( const ChatEvent *event )
{
   if( isServer || getOwner()->getStreamMode() != Net::PacketStream::RecordMode
       || !demoRecordPending )
      return;

   StreamIO *stream = getOwner()->getRecorderStream( this );
   UInt8 tag = SS_CHAT_DEMO_RECORD_TAG;
   stream->write( sizeof( tag ), &tag );
   event->packDemoRecord( stream );
}

// recordPacketEvent.  tag = classify( psc, obj ) ; 0 -> NULL ;
// stream = owner->getRecorderStream( psc, -1 ) (Net::PacketStream's, a member of the PSC) ;
// stream->write( 1, &tag byte ) ; return stream.
//@WRITTEN 0x0041b720 PlayerPacketStreamClient::recordPacketEvent
StreamIO *PlayerPacketStreamClient::recordPacketEvent( SimObject *object )
{
   PlayerPacketStreamClient *p = this;
   const DWORD tag = p->classifyRecordingConnection( (SimObject *) object );
   if( tag == 0 )
      return 0;
   StreamIO *stream = p->getOwner()->getRecorderStream( p );
   stream->write( (UInt8) tag );
   return stream;
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::updateDemoRecording -- one caller (the delegate's addStreamClients).
// Starts the recording's own header when this is a client PSC on a Record-mode stream
// that has not started yet:
//     stream = owner->getRecorderStream( this, -1 )
//     stream->getStatus() != OK -> printf( "ERROR: recording file error, not recording" ) ;
//                                   the recording flag cleared ; return
//     write( 1, tag 1 ) ; write( 1, len ) ; write( len, "V 001.000r" )     -- ssRecordArms.cpp's tag 1
// the end-time position is remembered ; write( 4, 0.0f ) ; write( 4, 0.0f )   -- start and end times
//     SimGame::isRecording = true
// t = $pref::RecordTimeOut ; t != 0.0f -> the timeout id is bumped ; post a RecordingTimeoutEvent
//     (id = the timeout id) at now + 60.0f * t to this PSC
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b764 PlayerPacketStreamClient::updateDemoRecording
void PlayerPacketStreamClient::updateDemoRecording()
{
   if(isServer
      || owner->getStreamMode() != Net::PacketStream::RecordMode
      || !demoRecordPending)
      return;

   StreamIO *sio = owner->getRecorderStream(this, 0xFFFFFFFF);
   if(sio->getStatus() != STRM_OK)
   {
      Console->printf("ERROR: recording file error, not recording");
      demoRecordPending = false;
      return;
   }

   UInt8 one = 1;
   sio->write(1, &one);
   const char *version = ssGameVersion;
   UInt8 len = (UInt8) strlen(version);
   sio->write(1, &len);
   sio->write((int) strlen(version), version);

   float zero = 0.0f;
   recordHeaderPos = sio->getPosition();
   sio->write(zero);
   sio->write(zero);
   SimGame::isRecording = true;

   const float timeout = Console->getFloatVariable("pref::RecordTimeOut", 0);
   if(timeout != 0.0f)
   {
      timeoutEventId++;
      postRecordingTimeout(manager, timeoutEventId, 60.0f * timeout + manager->getCurrentTime());
   }
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::notifyRecordOver -- called per
// client by PacketStream::endRecording before the footer.  It finishes the recording's
// time header and signs off:
//     stream = owner->getRecorderStream( this, -1 );  here = stream->getPosition();
// stream->setPosition( the END-time float's slot );
// write( 4, manager time - the recording's start time )
//     stream->setPosition( here );  write( 1, tag 2 );  SimGame::isRecording = false
// Tag 2 is the sign-off ssRecordArms.cpp's tag-2 arm reads (every original .rec ends `01 02 ff ff ff`).
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b938 PlayerPacketStreamClient::notifyRecordOver
void PlayerPacketStreamClient::notifyRecordOver()
{
   StreamIO *sio = owner->getRecorderStream(this, 0xFFFFFFFF);
   Int32 here = sio->getPosition();
   sio->setPosition(recordHeaderPos);
   float elapsed = manager->getCurrentTime() - streamTimeBase;
   sio->write(elapsed);
   sio->setPosition(here);
   sio->write((UInt8) 2);
   SimGame::isRecording = false;
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::writeRecorderStreamEntry.  Names a new camera target in the
// recording.  `target` is the object the camera now follows, `ghostObject` the object whose ghost
// index the record carries; the one caller is the focusCamera console command
// (esBasePlugin.cpp, Cmd_focusCamera).
// bind the cameras once
// not recording (server, stream mode, recording flag) -> camera mode = classify( target ) ; return
//     stream = owner->getRecorderStream( this, -1 )
// camera mode == 0 (the first camera of the recording): rewrite the start time in the header --
//     setPosition( the end-time slot ), write( 4, manager time - the start time ), the end-time slot = getPosition()
//     (now the END slot notifyRecordOver patches), setPosition( back )
// camera mode = classify( target ) ; write( 1, tag 3 ) ; write( 1, camera mode ) ;
//     write( 4, ghostObject ? netIndex : 0 )     -- the five bytes ssRecordArms.cpp's tag 3 reads
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041b9bc PlayerPacketStreamClient::writeRecorderStreamEntry
void PlayerPacketStreamClient::writeRecorderStreamEntry(SimObject *target, SimObject *ghostObject)
{
   if(!camerasBound)
      bindCameras();

   if(isServer
      || owner->getStreamMode() != Net::PacketStream::RecordMode
      || !demoRecordPending)
   {
      connectionClass = classifyRecordingConnection(target);
      return;
   }

   StreamIO *sio = owner->getRecorderStream(this, 0xFFFFFFFF);
   if(connectionClass == 0)
   {
      Int32 here = sio->getPosition();
      sio->setPosition(recordHeaderPos);
      float elapsed = manager->getCurrentTime() - streamTimeBase;
      sio->write(elapsed);
      recordHeaderPos = sio->getPosition();
      sio->setPosition(here);
   }

   connectionClass = classifyRecordingConnection(target);
   sio->write((UInt8) 3);
   sio->write((UInt8) connectionClass);
   if(ghostObject)
   {
      sio->write((Int32) ((SimNetObject *) ghostObject)->getNetIndex());
   }
   else
   {
      sio->write((Int32) 0);
   }
}

//---------------------------------------------------------------------------------------------
// PlayerPacketStreamClient::bindCameras.  It binds; it clears nothing.
// The five named cameras are found once, each through the manager's find-by-name
// virtual and a dynamic_cast to its own class; the cast result goes in the slot (null on a miss), a
// non-null one gets a deleteNotify, and the bound flag is set so nothing binds twice.  Order:
//     "orbitCamera"   "easyCamera"   "editCamera"
//     "flyCamera"   "splineCamera"
// PlayerPacketStreamClient::onDeleteNotify clears the slot and the byte again when one of them is deleted.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0041baf4 PlayerPacketStreamClient::bindCameras
void PlayerPacketStreamClient::bindCameras()
{
   SimObject *found;

   found = manager->findObject( "orbitCamera" );
   orbitCamera = dynamic_cast< SimCameraOrbit * >( found );
   if( orbitCamera )
      deleteNotify( orbitCamera );

   found = manager->findObject( "easyCamera" );
   easyCamera = dynamic_cast< SimCameraEasy * >( found );
   if( easyCamera )
      deleteNotify( easyCamera );

   found = manager->findObject( "editCamera" );
   editCamera = dynamic_cast< SimCameraEdit * >( found );
   if( editCamera )
      deleteNotify( editCamera );

   found = manager->findObject( "flyCamera" );
   flyCamera = dynamic_cast< SimCameraFly * >( found );
   if( flyCamera )
      deleteNotify( flyCamera );

   found = manager->findObject( "splineCamera" );
   splineCamera = dynamic_cast< SimCameraSpline * >( found );
   if( splineCamera )
      deleteNotify( splineCamera );

   camerasBound = true;
}

// PlayerPacketStreamClient::getCameraTargetForMode.  Binds first when the bound flag is clear, then
// answers the slot a recorder connection class selects (modes 4..10):
//     4 control object   5 orbit   6 easy   7 fly   8 spline   9 none   10 edit
//@WRITTEN 0x0041bc48 PlayerPacketStreamClient::getCameraTargetForMode
SimObject *PlayerPacketStreamClient::getCameraTargetForMode()
{
   if( !camerasBound )
      bindCameras();
   switch( connectionClass )
   {
      case RecorderOrbitCamera:  return orbitCamera;
      case RecorderFlyCamera:  return flyCamera;
      case RecorderEasyCamera:  return easyCamera;
      case RecorderEditCamera: return editCamera;
      case RecorderSplineCamera:  return splineCamera;
      case RecorderControlObject:  return controlObject;
   }
   return 0;
}

// PlayerPacketStreamClient::classifyRecordingConnection.  Binds once, then answers the record
// tag by which slot holds the object, compared in this order:
//     control object 4   orbit 5   easy 6   edit 10   spline 8   fly 7   none 0
// (a NULL object matches the first empty slot in that order).
//@WRITTEN 0x0041bca8 PlayerPacketStreamClient::classifyRecordingConnection
Int32 PlayerPacketStreamClient::classifyRecordingConnection( SimObject *obj )
{
   if( !camerasBound )
      bindCameras();
   if( obj == controlObject )  return RecorderControlObject;
   if( obj == orbitCamera )       return RecorderOrbitCamera;
   if( obj == easyCamera )        return RecorderEasyCamera;
   if( obj == editCamera )        return RecorderEditCamera;
   if( obj == splineCamera )      return RecorderSplineCamera;
   if( obj == flyCamera )         return RecorderFlyCamera;
   return RecorderNone;
}

// PlayerPacketStreamClient::setFreeCameraFlagAndRestoreView.
// When the free-camera flag is currently SET and the new value is clear, the view goes
// back to the recorded target: getCameraTargetForMode() is mounted on object 0x28b (the HUD's TSControl,
// found with no cast and no null test) with a null ghost object.  The flag is then always stored (the one
// writer in the image; the cycleCamera console command passes !flag).
//@WRITTEN 0x0041bd1c PlayerPacketStreamClient::setFreeCameraFlagAndRestoreView
void PlayerPacketStreamClient::setFreeCameraFlagAndRestoreView( bool freeCamera )
{
   if( gSSFreeCameraFlag && !freeCamera )
   {
      SimObject *target = getCameraTargetForMode();
      SimGui::TSControl *control = static_cast<SimGui::TSControl *>(
         getManager()->findObject( SimGui::HudManagerObjectId ) );
      if( control )   // stable build
         control->setObject( target, 0 );
#line 878
   }
   gSSFreeCameraFlag = freeCamera;
}

// The whole routine is transcribed except for the exec itself being harmless when the
// file is absent, which is the original situation for every campaign cinematic (see the header).
//@WRITTEN 0x0041bd60 PlayerPacketStreamClient::recordArmsExecCompanionScript
void PlayerPacketStreamClient::recordArmsExecCompanionScript()
{
   char buf[256];
   int  i;

   // The original routine tests nothing: the owner stream, its file name and the console are
   // used as they are.
   strcpy( buf, getOwner()->getRecordingFileName() );

   // Start at strlen-1 and walk backward to the last '.'.  The original
   // stops at index 0 (a test of the index against zero), so a name with no dot leaves the index at 0 and the
   // four bytes are written at the start of the buffer.  Reproduced.
   i = (int) strlen( buf ) - 1;
   while( i > 0 && buf[i] != '.' )
      i--;

   // One `movsd` from the constant ".cs" plus its NUL -- exactly four bytes.
   strcpy( &buf[i], ".cs" );

   Console->setVariable( "$tempVar", buf );
   Console->evaluate( "exec($tempVar);", true );
}

//@WRITTEN 0x0041bdf0 PlayerPacketStreamClient::cacheFrameTimeSeconds
void PlayerPacketStreamClient::cacheFrameTimeSeconds()
{
   gSSPscUpdateDelaySeconds =
      (float) ( (long double) getOwner()->getUpdateDelay() * 0.001L );
}

// The near and effects loops share ONE iterator `it`: its summed weight takes a register ahead of `this`, which then
// has no register and lives in the stack (as `cam` beside it).  The force-scope loop's stamp goes through a named
// Vehicle pointer (the object and the frame in registers), as in Vehicle::buildScopeAndCameraInfo.
//@WRITTEN 0x0041be28 DummyScopeObject::buildScopeAndCameraInfo
void DummyScopeObject::buildScopeAndCameraInfo( Net::GhostManager *gm, CameraInfo *cam )
{
   gSsScopeFrame++;

   cam->pos         = psc->ssGetScopePos();
   cam->orientation.set();
   cam->camera      = this;
   cam->fov         = 1.1f;

   if( psc->ssGetControlObject() )
   {
      gm->objectInScope( psc->ssGetControlObject() );
      psc->ssGetControlObject()->scopeFrameStamp = gSsScopeFrame;
   }

   // ---- THE force-SCOPE LIST -----------------------------------------
   // manager->findObject( 0x289 ), no null test.  Its vector is read raw:
   // the count is re-read every pass and the array at every use.
   {
      SimManager *mgr = getManager();                                    // re-read as in the original
      ForceScopeHandler *fsh = (ForceScopeHandler *) mgr->findObject( SimForceScopeHandlerId );
      VectorPtr<SimNetObject *> *vec = &fsh->objects;
      for( Int32 i = 0; i < vec->size(); i++ )
      {
         gm->objectInScope( (*vec)[ i ] );
         if( (*vec)[ i ]->getType() & SimVehicleObjectType )
         {
            Vehicle *v = (Vehicle *) (*vec)[ i ];
            v->scopeFrameStamp = gSsScopeFrame;
         }
      }
   }

   // ---- the near query ------------------------------------------------
   // type mask 0x4210, box = scope position +- 1200.0f (0x44960000).
   SimContainerQuery q;
   q.id     = 0;
   q.type   = (UInt32) -1;
   q.mask   = 0x4210;
   q.detail = 0;
   q.box.fMin = psc->ssGetScopePos();  q.box.fMin -= Point3F( 1200.0f, 1200.0f, 1200.0f );
   q.box.fMax = psc->ssGetScopePos();  q.box.fMax += Point3F( 1200.0f, 1200.0f, 1200.0f );
   SimContainerList list;
   SimContainer *root = (SimContainer *) getManager()->findObject( SimRootContainerId );
   root->findIntersections( q, &list );
   SimContainer **it;
   for( it = list.begin(); it != list.end(); it++ )
   {
      SimContainer *o = *it;
      if( !o->isScopeEligible() )
         continue;
      gm->objectInScope( o );
      if( o->getType() & SimVehicleObjectType )
         ( (Vehicle *) o )->scopeFrameStamp = gSsScopeFrame;
   }

   // ---- the effects query ----------------------------------------------
   // box = scope position +- 1000.0f, mask 0x21400100; the list is reused (count
   // reset).
   q.box.fMin = psc->ssGetScopePos();  q.box.fMin -= 1000.0f;
   q.box.fMax = psc->ssGetScopePos();  q.box.fMax += 1000.0f;
   q.mask = 0x21400100;
   list.clear();
   root->findIntersections( q, &list );
   for( it = list.begin(); it != list.end(); it++ )
   {
      SimContainer *o = *it;
      if( !o->isScopeEligible() )
         continue;
      if( o->getType() & SimProjectileObjectType )
      {
         gm->objectInScope( o );
      }
      else
      {
         // A clear flag: scoped.  Set: scoped only when the client already holds a ghost of it
         // (getGhostIndex != -1).  Read unchecked, as ssVehicleScope.cpp.
         if( ( (Vehicle *) o )->hudSpeedScaleBytes[ 2 ] && gm->getGhostIndex( o ) == -1 )
            continue;
         gm->objectInScope( o );
      }
   }

   // ---- THE ONE-SHOT scopers -------------------------------------------
   // The one-shot scoper list walked by pointer, the end re-computed every pass.
   // r2 = squared distance from the camera; in scope unless r2 > 250000.0f.
   for( OneShotScoper **so = gOneShotScopers.begin(); so != gOneShotScopers.end(); so++ )
   {
      OneShotScoper *s = *so;
      if( !s->isScopeEligible() )
         continue;
      const Point3F *at = &s->at;
      const Point3F d = *at - cam->pos;
      const float r2 = m_dot( d, d );
      if( r2 > 250000.0f )
         continue;
      gm->objectInScope( s );
   }
}
