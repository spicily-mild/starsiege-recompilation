//
// cdAudio.h -- CDAudio, recovered from Starsiege.exe.
//
// Declared here rather than inside esBasePlugin.cpp because a second translation unit now needs
// it: getRedbookDevice returns one.  It was originally kept local to avoid pulling
// redbook.h into everything that wants the recovered well-known ids; that reason still holds, so
// this is a separate header rather than an addition to ssServerObjects.h.
//
#ifndef _SSCDAUDIO_H_
#define _SSCDAUDIO_H_

#include <simBase.h>
#include <redbook.h>

// 0x28a = 650, continuing the Starsiege-only well-known id block: 640 Database,
// 649 ForceScopeHandler, 650 here, 651 SimGui::HudManager.
#define SimCdAudioObjectId   650      // 0x28a

//
// 0x88 (136) bytes, RTTI name CDAudio.  A Starsiege subclass of this tree's
// Redbook: constructRedbookController calls Redbook's constructor and then installs
// its own vtable, which fixes sizeof(Redbook) at 0x6c and makes these fields sum exactly to 0x88.
//
class CDAudio : public Redbook
{
   typedef Redbook Parent;

  protected:
   Vector<UInt32> playlist;            // constructed with block size 5: the playlist
   Int32 nextTrackIndex;                     // the index of the next playlist entry
   bool  trackChangePending;          // set when a track-change message is posted to this object, cleared by stop / onPlayStopped
   Int32 playlistHalted;                     // 1 once the playlist is cleared or stopped, 0 once a track starts

  public:
   CDAudio();
   void advanceToNextTrack();
   void finishFadeOut();
   virtual bool processEvent( const SimEvent *event );
   void postRedbookTrackChangeEvent();   // a SimMessageEvent to this object a tenth of a second on (needs the volume mixer)
   bool getTrackChangePending();
   void setPlaylist( Int32 count, const UInt32 *tracks );
   void clearPlaylist();
   void restartPlaylist();
   virtual void stop();                  // of the CDAudio vtable: also forgets the playlist
   virtual void onPlayStopped();
   void saveOrRestorePlaylistOnFocus();  // called by messageLoop on an app-active change
};

#endif // _SSCDAUDIO_H_
