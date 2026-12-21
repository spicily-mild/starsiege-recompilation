#include "simGame.h"
#include <cdAudio.h>
#include <gwMain.h>

#include "soundFX.h"
#include <ssHudManager.h>
#include <grdFile.h>

#define SS_REDBOOK_DEVICE_SET_ID   47

//---------------------------------------------------------------------------------------------
// ShellMusic -- promoted out of the empty-stub list in ssGameClasses.cpp.
//
// It derives from SimObject, so m_handle and m_playState are its first two fields.  m_handle is the live sound handle that startShellMusic guards on and
// applyVolumeToCurrentSound re-selects; m_playState (0 cleared, 1 stopped, 2 playing; setShellMusicMode writes it) is read by none that
// has been found.
class ShellMusic : public SimObject
{
   typedef SimObject Parent;

  public:
   SFX_HANDLE m_handle;
   Int32      m_playState;

   ShellMusic();
   bool onAdd();
   bool processEvent( const SimEvent *event );

   DECLARE_PERSISTENT(ShellMusic);
};

// CDAudio is a Starsiege subclass of this tree's `Redbook`: its constructor runs Redbook's and then
// installs its own vtable. It adds a playlist vector, two ints and a byte. Its constructor stores the
// id that continues the Starsiege well-known id block (after Database and ForceScopeHandler).
// It is declared here rather than in ssServerObjects.h so that redbook.h is not pulled into every
// translation unit that wants the recovered ids. Fields whose purpose is not established are named
// for their offsets, as SSTimerSet does.
CDAudio::CDAudio() :
   playlist( 5 )
{
   nextTrackIndex = 0;
   trackChangePending = false;
   id      = SimCdAudioObjectId;
   playlistHalted = 1;
}

// replace the playlist with the command's tracks (those on the disc, past the data track), then
// either stop a device that is playing (the pending message starts the first entry) or start the first entry.
//@WRITTEN 0x0055cf78 CDAudio::setPlaylist
void CDAudio::setPlaylist( Int32 count, const UInt32 *tracks )
{
   if( isPlaying() && !getTrackChangePending() )
      postRedbookTrackChangeEvent();

   playlist.clear();
   nextTrackIndex = 0;
   UInt32 trackCount = getTrackCount();
   for( Int32 i = 0; i < count; i++ )
      if( tracks[ i ] >= 2 && tracks[ i ] <= trackCount )
         playlist.push_back( tracks[ i ] );

   if( !getTrackChangePending() )
   {
      if( isPlaying() )
      {
         playlistHalted = 1;
         adjustVolume( desiredVolume );
         Redbook::stop();
      }
      else if( playlist.size() )
         advanceToNextTrack();
   }
}

//@WRITTEN 0x0055d078 CDAudio::onPlayStopped
void CDAudio::onPlayStopped()
{
   trackChangePending = false;
   adjustVolume( desiredVolume );
   advanceToNextTrack();
}

//@WRITTEN 0x0055d098 CDAudio::clearPlaylist
void CDAudio::clearPlaylist()
{
   playlist.clear();
   nextTrackIndex = 0;
   playlistHalted = 1;
}

//@WRITTEN 0x0055d0b0 CDAudio::restartPlaylist
void CDAudio::restartPlaylist()
{
   playlist.clear();
   nextTrackIndex = 0;
   playlistHalted = 1;
   if( volumeInitialized )
      postRedbookTrackChangeEvent();
   else
   {
      trackChangePending = false;
      Redbook::stop();
   }
}

//@WRITTEN 0x0055d0e4 CDAudio::stop
void CDAudio::stop()
{
   playlistHalted = 1;
   playlist.clear();
   nextTrackIndex = 0;
   trackChangePending = false;
   adjustVolume( desiredVolume );
   Redbook::stop();
}

//---------------------------------------------------------------------------------------------
// The track-change message and the playlist commands the CDAudioCommandEvent's client half drives
//---------------------------------------------------------------------------------------------

// with the volume mixer set up, flag the change and message this object 0.1 s from now; the
// message (type 0x401, payload 0) is what steps the device on to the next playlist entry.
//@WRITTEN 0x0055d118 CDAudio::postRedbookTrackChangeEvent
void CDAudio::postRedbookTrackChangeEvent()
{
   if( volumeInitialized )
   {
      trackChangePending = true;
      SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, 0 );
   }
}

// the fade is done: forget the pending change, put the volume back and stop the device.
//@ 0x0055d1ac
void CDAudio::finishFadeOut()
{
   trackChangePending = false;
   adjustVolume( desiredVolume );
   Redbook::stop();
}

//@WRITTEN 0x0055d1cc CDAudio::getTrackChangePending
bool CDAudio::getTrackChangePending()
{
   return trackChangePending;
}

// Plays the playlist entry at nextTrackIndex (Redbook::play), clears playlistHalted, and steps
// nextTrackIndex round the list. Does nothing on an empty playlist.
//@WRITTEN 0x0055d1d4 CDAudio::advanceToNextTrack
void CDAudio::advanceToNextTrack()
{
   if( playlist.size() )
   {
      play( playlist[ nextTrackIndex ] );
      playlistHalted = 0;
      nextTrackIndex++;
      if( nextTrackIndex >= playlist.size() )
         nextTrackIndex = 0;
   }
}

// the track-change message fades the device out in steps of 0.05 and posts itself again until it is silent, then
// finishes; the mixer notification records the volume the app set.
//@ 0x0055d20c
bool CDAudio::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         if( !trackChangePending )
            return true;
         {
            Flt32 volume = getVolume();
            volume = 0.05f + volume;
            if( volume >= 1.0f )
               finishFadeOut();
            else
            {
               adjustVolume( volume );
               SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, 0 );
            }
         }
         return true;

      case SimMIXNotifyEventType:
         if( !trackChangePending )
            desiredVolume = getVolume();
         return true;
   }
   return Redbook::processEvent( event );
}

// Finds the CD audio device: the first object of the client manager's redbook set, or NULL when the
// set is missing or empty.
CDAudio *getRedbookDevice()
{
   SimManager *manager = SimGame::get()->getManager(SimGame::CLIENT);

   SimSet *set = dynamic_cast<SimSet *>(manager->findObject((SimObjectId)SS_REDBOOK_DEVICE_SET_ID));
   if (!set)
      return NULL;

   if (!set->size())
      return NULL;

   return dynamic_cast<CDAudio *>(*set->begin());
}

// Called by the message loop when the application's active flag changes and getRedbookDevice()
// returns a device. Active: the saved playlist and track index come back (the index steps back one,
// wrapping to the last entry), and unless playlistHalted is set the track is started again. Inactive:
// the playlist and index are saved, the device is stopped, and playlistHalted is kept. The saved copy
// is a function-local static vector.
//@WRITTEN 0x0055d3a8 CDAudio::saveOrRestorePlaylistOnFocus
void CDAudio::saveOrRestorePlaylistOnFocus()
{
   static int savedTrack = 0;
   static Vector<UInt32> savedPlaylist;
   if( GWMain::foreground )
   {
      nextTrackIndex = savedTrack;
      playlist = savedPlaylist;
      nextTrackIndex--;
      if( nextTrackIndex < 0 )
         nextTrackIndex = playlist.size() - 1;
      if( !playlistHalted )
         advanceToNextTrack();
   }
   else
   {
      Int32 keep = playlistHalted;
      savedTrack = nextTrackIndex;
      savedPlaylist = playlist;
      stop();
      playlistHalted = keep;
   }
}

// The instance ShellMusic::onAdd records; the module's statics (savedTrack above, then this) follow the code that comes first in the source.
ShellMusic *gShellMusic = NULL;

IMPLEMENT_PERSISTENT_TAG( ShellMusic, FOURCC( 'S', 'H', 'M', 'C' ) );

// Out of line as in the original: TaggedClass<ShellMusic>::create calls this body rather than
// inlining it.
//@WRITTEN 0x0055d4a0 ShellMusic::ShellMusic
ShellMusic::ShellMusic() : m_handle(0), m_playState(0)
{
}

bool ShellMusic::onAdd()
{
   if (!Parent::onAdd())
      return false;
   gShellMusic = this;
   return true;
}

// convertFromLinear is the engine's own (soundFX.cpp); it is only declared here, the same way
// soundFXBuffer.cpp declares it, because soundFX.h does not. It is -log2( max( v, 0.01 ) ) * 0.069,
// a perceptual attenuation curve with the quotient rounded to a float before the negation.
namespace Sfx
{
   extern float convertFromLinear(float vol);
}

void applyVolumeToCurrentSound( float in_volume );

// Starts the shell music unless a handle is already live or the $pref::playShellMusic preference is
// off (it defaults to on). The sound lookup and play is the SoundFX header's inline Manager::Play;
// neither the console nor the manager is tested for null. m_playState is zeroed here and never read
// by this function, and no reader has been found, so it carries no meaning.
void startShellMusic()
{
   ShellMusic *music = gShellMusic;
   if (!music || music->m_handle)
      return;

   if (!Console->getBoolVariable("$pref::playShellMusic", true))
      return;

   music->m_playState = 0;

   music->m_handle = Sfx::Manager::Play(SimGame::get()->getManager(SimGame::CLIENT), IDSFX_SHELL_MUSIC);

   applyVolumeToCurrentSound(Sfx::convertFromLinear(Sfx::Manager::sm_2dVolumeAtten));
}

// Stops the music and clears the handle. The order is the whole content of the function: the handle is
// cleared unconditionally at the end, even when nothing was stopped; clearing it only inside a lookup
// success would leave startShellMusic's `if (m_handle) return` guard permanently true after one failed
// lookup, and the music would never start again. The manager is not null-checked; the lookup-and-stop
// is the SoundFX header's inline Manager::Stop.
void stopCurrentSfx()
{
   ShellMusic *music = gShellMusic;
   if (!music || !music->m_handle)
      return;

   Sfx::Manager::Stop(SimGame::get()->getManager(SimGame::CLIENT), music->m_handle);

   music->m_handle  = 0;
   music->m_playState = 0;
}

// Despite the name it restarts nothing: it refreshes the stored handle from selectHandle's return,
// which is 0 once the buffer has been recycled. (This and applyVolumeToCurrentSound are the two
// sites showing that selectHandle returns a value.)
void restartMenuMusicHandle()
{
   ShellMusic *music = gShellMusic;
   if (!music || !music->m_handle)
      return;

   music->m_playState = 0;

   Sfx::Manager *sfx = Sfx::Manager::find(SimGame::get()->getManager(SimGame::CLIENT));

   music->m_handle = sfx->selectHandle(music->m_handle);
}

// Sets the music's volume. The handle is re-selected and stored back before the volume is set:
// selectHandle returns the handle actually made current, which need not be the one passed in once a
// sound has been recycled; dropping that store would leave a stale handle that still looks live to
// startShellMusic's guard. Neither the manager nor the lookup result is tested.
void applyVolumeToCurrentSound(float in_volume)
{
   ShellMusic *music = gShellMusic;
   if (!music || !music->m_handle)
      return;

   Sfx::Manager *sfx = Sfx::Manager::find(SimGame::get()->getManager(SimGame::CLIENT));

   music->m_handle = sfx->selectHandle(music->m_handle);
   sfx->setVolume(in_volume);
}

static inline void postShellMusicMessage(SimManager *manager, ShellMusic *target)
{
   SimTime when = manager->getCurrentTime() + 0.1f;
   SimMessageEvent *event = new SimMessageEvent;
   event->time = when;
   event->message = 0;
   target->postEvent(event);
}

// Does nothing without live music. Otherwise it stores the mode word twice (0, then 1 or 2) and posts
// a SimMessageEvent (message 0) to the music, 0.1 s from now on the client manager's clock: the cue to
// fade. The SPMain screen sets it true on start and false on every way out. The post is an inline
// taking the target and the time, and `music` stays in a register of its own.
//@WRITTEN 0x0055d64c setShellMusicMode
void setShellMusicMode(bool playing)
{
   ShellMusic *music = gShellMusic;
   if (!music || !music->m_handle)
      return;

   music->m_playState = 0;
   music->m_playState = playing ? 2 : 1;
   postShellMusicMessage(SimGame::get()->getManager(SimGame::CLIENT), music);
}

// The SimMessageEvent setShellMusicMode posts steps the fade one tenth of a second at a time: state 2
// (playing) fades the sound manager's volume up toward 1, state 1 (stopped) fades it down to the 2D
// attenuation floor; at the end the state returns to 0, otherwise the message is posted again.
//@ 0x0055d704
bool ShellMusic::processEvent( const SimEvent *event )
{
   switch( event->type )
   {
      case SimMessageEventType:
         if( !m_handle )
            m_playState = 0;
         if( !m_playState )
            break;
         {
            Sfx::Manager *sfx = Sfx::Manager::find( manager );
            m_handle = sfx->selectHandle( m_handle );
            float volume = sfx->getVolume();
            if( m_playState == 2 )
            {
               float full = 1.0f;
               if( volume >= full )
                  break;
               volume = volume * 0.9f + 1.5f;
               if( volume > full )
               {
                  volume = full;
                  m_playState = 0;
               }
               else
                  SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, 0 );
               sfx->setVolume( volume );
            }
            else
            {
               float floor = Sfx::convertFromLinear( Sfx::Manager::sm_2dVolumeAtten );
               if( volume <= floor )
                  break;
               volume = volume * 0.6f;
               if( volume < floor )
               {
                  volume = floor;
                  m_playState = 0;
               }
               else
                  SimMessageEvent::post( this, manager->getCurrentTime() + 0.1f, 0 );
               sfx->setVolume( volume );
            }
            return true;
         }
   }
   return false;
}
