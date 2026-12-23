//----------------------------------------------------------------------------------------------
// ssSplashDelegate.cpp -- SimGui::SplashDelegate, the first screen of a launch (Splash.gui); see ssIntroDelegates.cpp for the chain.
//----------------------------------------------------------------------------------------------
#include "simGuiCanvas.h"
#include <grdFile.h>                // the .sae/.dtb/.dtf default-argument literals start the pool
#include "console.h"
#include "soundFX.h"
#include "fearGuiSmacker.h"
#include "ssIntroDelegates.h"
#include "ssCpuPreferences.h"
#include "splashDelegate.h"

extern void  stopCurrentSfx();

void splashSelect3DHardware( const char *name );

namespace SimGui
{

//@WRITTEN 0x0053a3e0

bool SplashDelegate::ensureDefaultPrefsExist( float *outMeasuredMhz, int *outCpuClass,
                                              int *outPreferenceScriptMhz,
                                              bool *outMeasurementSucceeded )
{
   FileRStream fs;
   if( fs.open( "defaultPrefs.cs" ) )
      return false;
   writePreferenceGuarded( outMeasuredMhz, outCpuClass, outPreferenceScriptMhz,
                             (unsigned char *) outMeasurementSucceeded );
   if( outPreferenceScriptMhz )
   {
      Console->evaluatef( "exec(\"IRCDefaults.cs\");" );
      Console->evaluatef( "exec(prefs%i);", *outPreferenceScriptMhz );
      Console->evaluate( "saveDefaultPrefs();", false );
      loadModule( NULL );
   }
   return true;
}
//@WRITTEN 0x0053a4a0

DWORD SplashDelegate::onMessage( SimObject *sender, DWORD msg )
{
   switch( msg )
   {
      case IDGUI_MAIN_MENU:
         Console->setIntVariable( "$Gui::MainMenuTab", IDMMT_MAIN );
         if( m_canvas->getTopDialog() )
            return 1;
         enterIntro();
         return 1;
   }
   return Responder::onMessage( sender, msg );
}
//@WRITTEN 0x0053a4ec

void SplashDelegate::enterIntro()
{
   initSoundSystemFromPref();
   Console->setBoolVariable( "$Gui::RecorderMain", true );
   m_canvas->onMessage( NULL, IDGUI_INTRO );
}
//@WRITTEN 0x0053a51c

void SplashDelegate::initSoundSystemFromPref()
{
   static const int kTag[ 4 ] = { IDSTR_DIRECT_SOUND, IDSTR_DIRECT_SOUND3D, IDSTR_DIRECT_AUREAL3D, IDSTR_DIRECT_CREATIVE_LIVE3D };
   static const char *const kFlag[ 4 ] =
      { "$pref::useDSound", "$pref::useDSound3D", "$pref::useAureal3D", "$pref::useLive3D" };
   const char *sys = Console->getVariable( "$pref::SoundSystem" );
   if( !sys || !*sys )
      return;
   Sfx::Manager *sfx = Sfx::Manager::find( manager );
   if( !sfx )
      return;
   sfx->close();
   int i;
   for( i = 0; i < 4; i++ )
      Console->setBoolVariable( kFlag[ i ], false );
   for( i = 0; i < 4; i++ )
      if( stricmp( sys, SimTagDictionary::getString( manager, kTag[ i ] ) ) == 0 )
      {
         Console->setBoolVariable( kFlag[ i ], true );
         sfx->open();
         break;
      }
}
//@WRITTEN 0x0053a5e4

void SplashDelegate::onKeyDown( const Event &event )
{
   if( event.ascii == SS_SPLASH_KEY_SKIP )
      enterIntro();
   Responder::onKeyDown( event );
}
//@WRITTEN 0x0053a604

// Runs only for the splash root, tag 160001.
void SplashDelegate::onNewContentControl( Control *, Control *newGui )
{
   if( !newGui || newGui->getTag() != IDBMP_LOGO )
      return;
   float measuredMhz;
   int preferenceScriptMhz;
   bool measurementSucceeded;
   if( ensureDefaultPrefsExist( &measuredMhz, NULL, &preferenceScriptMhz, &measurementSucceeded ) )
   {
      Console->setBoolVariable( "$Gui::DefaultPrefsInit", true );
      Console->setIntVariable( "$Gui::DefaultPrefsSpeed", (int) measuredMhz ); // __ftol
      Console->setIntVariable( "$Gui::DefaultPrefsHz", preferenceScriptMhz );
      Console->setBoolVariable( "$Gui::DefaultPrefsCompat", measurementSucceeded );
   }
#if STARSIEGE_VERSION >= 1004
   Console->setIntVariable( "$pref::maxWaveTime", 15 );   // 1.004 sets it on every start
#endif
   Console->evaluate( "exec(\"DefaultPrefs.cs\");", true );
   splashSelect3DHardware( Console->getVariable( "$pref::3DCardType" ) );
   bool fullScreen = Console->getBoolVariable( "$pref::GWC::SIM_IS_FULLSCREEN", true );
   Sfx::Manager::sm_2dVolumeAtten = Console->getFloatVariable( "$pref::2DAudioVolume", 1.0f );
   if( Sfx::Manager::sm_2dVolumeAtten < 0.0f ) Sfx::Manager::sm_2dVolumeAtten = 0.0f;
   if( Sfx::Manager::sm_2dVolumeAtten > 1.0f ) Sfx::Manager::sm_2dVolumeAtten = 1.0f;
   Sfx::Manager::sm_3dVolumeAtten = Console->getFloatVariable( "$pref::3DAudioVolume", 1.0f );
   if( Sfx::Manager::sm_3dVolumeAtten < 0.0f ) Sfx::Manager::sm_3dVolumeAtten = 0.0f;
   if( Sfx::Manager::sm_3dVolumeAtten > 1.0f ) Sfx::Manager::sm_3dVolumeAtten = 1.0f;

   HDC dc = GetDC( m_canvas->getHandle() );          // never released, as in the original
   if( dc )
   {
      if( GetDeviceCaps( dc, BITSPIXEL ) < 8 )
      {
         MessageBoxA( NULL, SimTagDictionary::getString( IDSTR_8BIT_REQUIRED ),
                      SimTagDictionary::getString( IDSTR_ADN_MESG_BOX_CAP_ALERT ), MB_ICONHAND );
         exit( 1 );
      }
      if( GetDeviceCaps( dc, BITSPIXEL ) == 8 )
      {
         MessageBoxA( NULL, SimTagDictionary::getString( IDSTR_ADN_RECOMMEND_8BIT ),
                      SimTagDictionary::getString( IDSTR_ADN_MESG_BOX_CAP_ALERT ), MB_ICONHAND );
         g_oglDisabled = true;
      }
   }

   const char *dev = Console->getVariable( "$pref::GWC::SIM_FS_DEVICE" );
   if( !dev || !*dev )
      dev = "Glide";
   Console->evaluatef( "setFullscreenDevice(simCanvas, \"%s\");", dev );
   dev = Console->getVariable( "$pref::GWC::SIM_WINDOWED_DEVICE" );
   if( dev && *dev )
      Console->evaluatef( "setWindowedDevice(simCanvas, \"%s\");", dev );

   GWCanvas *gw = dynamic_cast<GWCanvas *>( manager->findObject( "simCanvas" ) );
   if( gw && fullScreen )
      gw->setFullScreen( true );

   newGui->setMouseCursorTag( IDCUR_CLEAR );
   ActiveCtrl *root = dynamic_cast<ActiveCtrl *>( newGui );
   if( root ) root->setSelectedCursorTag( IDCUR_CLEAR );
   for( Control::iterator i = newGui->begin(); i < newGui->end(); i++ )
   {
      Control *c = static_cast<Control *>( *i );
      c->setMouseCursorTag( IDCUR_CLEAR );
      ActiveCtrl *ac = dynamic_cast<ActiveCtrl *>( c );
      if( ac ) ac->setSelectedCursorTag( IDCUR_CLEAR );
   }
}
//@WRITTEN 0x0053a924

//==============================================================================================

bool SplashDelegate::onAdd()
{
   if( !Parent::onAdd() )
      return false;
   m_canvas = static_cast<Canvas *>( manager->findObject( "simCanvas" ) );
   Console->printf( "SPLASH: %08x", (unsigned) m_canvas->getHandle() );
   m_canvas->captureAllInputs( true );
   DeleteFileA( "tempAddrBook.cs" );
   return true;
}

}; // namespace SimGui
