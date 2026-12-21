// the guarded CPU preference measurement, then the search-path and CD-volume helpers that share its module
#include <ssSubsystemQueries.h>      // the header statics lead the module, in the original order
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <grdFile.h>                           // only for its default-argument literals ".dtb", ".dtf": the pool opens ".dtb .dtf .sae"
#include <g_timer.h>
#include <simGame.h>
#include <ssFxDetail.h>
#include <ssDetailPreferences.h>
#include <simTerrain.h>
#include <simdebris.h>
#include <simExplosion.h>
#include <simFire.h>
#include <simStarField.h>
#include <simPlanet.h>
#include <ssSquadOrder.h>
#include <ssCpuPreferences.h>
#include <ssTags.h>

#pragma option -x

// Tribes' getCPUMetrics (program/code/cpuSpeed.cpp) is this function's later version: the unsized table, the tick
// local reused for the elapsed time, the empty wait loop and the float division by 1000 are its forms.
//@WRITTEN 0x00462258 writePreferenceGuarded
void __fastcall writePreferenceGuarded( float *outMeasuredMhz, int *outCpuClass,
                                        int *outPreferenceScriptMhz,
                                        unsigned char *outMeasurementSucceeded )
{
   SSCpuPreferenceRow table[] = SS_CPU_PREFERENCE_ROWS_INITIALIZER;
   float measuredMhz;
#ifdef __clang__
   jmp_buf portSehJmp;   // port: Borland try/except is an SEH frame; clang i686-mingw has none (measured), see borland_rtl.c
   port_seh_begin( &portSehJmp );
   if( setjmp( portSehJmp ) == 0 )
#else
   try
#endif
#line 33
   {
      gfx_push_time();
      DWORD clicks = GetTickCount();
      while( GetTickCount() < clicks + SS_CPU_MEASUREMENT_WINDOW_MS );
      clicks = GetTickCount() - clicks;
      DWORD cycles = gfx_pop_time();
      if( outMeasurementSucceeded ) *outMeasurementSucceeded = 1;
      measuredMhz = ( (float) cycles / (float) clicks ) / 1000;
      if( outMeasuredMhz ) *outMeasuredMhz = measuredMhz;
   }
#ifdef __clang__
   if( port_seh_end() )   // port: true when the block faulted (vectored handler + setjmp, borland_rtl.c; clang i686-mingw has no SEH)
#else
   except( EXCEPTION_EXECUTE_HANDLER )
#endif
#line 44
   {
      measuredMhz = SS_CPU_FALLBACK_ESTIMATE_MHZ;
      if( outMeasurementSucceeded ) *outMeasurementSucceeded = 0;
   }
   int i = 0;
   while( table[i].cpuClass != 0 && (float) table[i].upperBoundMhz < measuredMhz )
      i++;
   if( outCpuClass ) *outCpuClass = table[i].cpuClass;
   if( outPreferenceScriptMhz ) *outPreferenceScriptMhz = table[i].preferenceScriptMhz;
}

// The options screen's slider table (HudDlgPrefPopUp::onAdd reads it): label tag, console variable,
// minimum, initial, maximum.
const SSPreferenceSlider gSsPreferenceSliders[ SS_PREFERENCE_SLIDER_COUNT ] =
{
   { IDSTR_2D_AUDIO_VOLUME, "$pref::2DAudioVolume", 0, .5f, 1 },
   { IDSTR_3D_AUDIO_VOLUME, "$pref::3DAudioVolume", 0, .5f, 1 },
   { IDSTR_CD_AUDIO_VOLUME, "$pref::CDAudioVolume", 0, .5f, 1 },
   { IDSTR_PREF_GAMMA, "$pref::Display::gammaValue", .7f, 1, 2 },
   { IDSTR_PREF_SCENERY_DETAIL, "$pref::sceneryDetail", 0, .5f, 1 },
   { IDSTR_PREF_VEHICLE_DETAIL, "$pref::vehicleDetail", 0, .5f, 1 },
   { IDSTR_PREF_FX_DETAIL, "$pref::fxDetail", 0, .5f, 1 },
   { IDSTR_PREF_AUTO_DETAIL, "$pref::autoDetail", 0, .5f, 1 }
};

// The detail-preference tables: how each detail slider drives the scenery, vehicle and effect
// settings.
static InterpEntry ssSceneryDetailEntries[9] =
{
   { 0.0f, 1.0f, 500.0f, 5000.0f, 10000.0f, &SimTerrain::PrefVisibleDistance, 0.0f, 0.0f, 0.0f },
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &SimTerrain::PrefPerspectiveDistance, 1.0f, 0.05f, 0.0f },
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &SimTerrain::PrefDetail, 1.0f, 0.05f, 0.0f },
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &SimTerrain::PrefTerrainTextureDetail, 1.0f, 0.05f, 0.0f },
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &ssScenerySkyDetail, 1.0f, 0.05f, 0.0f },
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &SimStarField::PrefStars, 0.5f, 0.05f, 0.0f },
   { 0.0f, 1.0f, 0.3f, 5.0f, 20.0f, &ssSceneryShadowShapeDetailScale, 1.0f, 0.05f, 0.0f },
   { 0.0f, 0.7f, 0.0f, 0.5f, 1.0f, &ssSceneryShadowPerspectiveScale, 1.0f, 0.05f, 0.0f },
   { 0.8f, 1.0f, 0.0f, 0.1f, 1.0f, &ssSceneryShadowSize, 0.0f, 0.0f, 0.0f }
};
InterpSet ssSceneryDetailSet( 9, ssSceneryDetailEntries, -1.0f, -9.0f, 1.0f );

static InterpEntry ssVehicleDetailEntries[4] =
{
   { 0.0f, 1.0f, 0.3f, 5.0f, 20.0f, &ssVehicleShapeDetailScale, 0.5f, 0.05f, 0.0f },
   { 0.0f, 0.4f, 0.0f, 0.8f, 1.0f, &ssVehicleShadowRenderFactor, 0.0f, 0.0f, 0.0f },
   { 0.5f, 1.0f, 0.0f, 0.1f, 1.0f, &ssVehicleShadowDetailScale, 0.0f, 0.0f, 0.0f },
   { 0.7f, 1.0f, 0.0f, 0.5f, 1.0f, &ssVehicleAnimationDetail, 0.5f, 0.01f, 0.0f }
};
InterpSet ssVehicleDetailSet( 4, ssVehicleDetailEntries, -1.0f, -9.0f, 1.0f );

static InterpEntry ssFxDetailEntries[7] =
{
   { 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, &SimExplosionCloud::detailScale, 1.0f, 0.05f, 0.0f },
   { 0.0f, 0.7f, 0.0f, 0.5f, 1.0f, &SimDebrisCloud::detailScale, 0.5f, 0.05f, 0.0f },
   { 0.8f, 1.0f, 0.0f, 0.1f, 1.0f, &ssFxSmokeDustDetail, 0.0f, 0.0f, 0.0f },
   { -1.0f, 0.5f, 0.0f, 0.0f, 0.0f, &SimExplosion::DynamicLighting, 0.5f, 0.05f, 0.0f },
   { -1.0f, 0.6f, 0.0f, 0.0f, 0.0f, &ssWeaponDynamicLighting, 0.5f, 0.05f, 0.0f },
   { -1.0f, 0.6f, 0.0f, 0.0f, 0.0f, &SimFire::DynamicLighting, 0.5f, 0.05f, 0.0f },
   { -1.0f, 0.7f, 0.0f, 0.0f, 0.0f, &LensFlare::renderDetail, 0.0f, 0.0f, 0.0f }
};
InterpSet ssFxDetailSet( 7, ssFxDetailEntries, -1.0f, -9.0f, 1.0f );

// The volumes copied off the CD.
Vector<const char *> gSsCopiedVolumeNames;

//============================================================================================
// The four functions that close this module.
//============================================================================================

// Despite its name this is setResourceSearchPath, not a module loader.  A non-empty module name
// becomes $consoleWorld::appendedSearchPath and the default search path is "$basePath;name"; a
// null or empty name clears the appended path and the default falls back to $basePath alone.
// The path is built in a 4 kb stack buffer.
void loadModule(const char* in_pName)
{
   char buffer[ 4096 ];

   if (in_pName != 0 && *in_pName != '\0') {
      // The appended path becomes the module name outright.
      Console->setVariable("$consoleWorld::appendedSearchPath", in_pName);

      sprintf(buffer, "%s;%s", Console->getVariable("$basePath"), in_pName);

      Console->setVariable("$consoleWorld::defaultSearchPath", buffer);
   } else {
      // The appended path is cleared...
      Console->setVariable("$consoleWorld::appendedSearchPath", "");

      Console->setVariable("$consoleWorld::defaultSearchPath", Console->getVariable("$basePath"));
   }
}

// False for a path on a CD-ROM drive ("X:" and GetDriveType == DRIVE_CDROM), true for everything else.
//@WRITTEN 0x0046243c isPathOnFixedDrive
bool isPathOnFixedDrive( const char *path )
{
   if( path[ 1 ] == ':' )
   {
      char root[ 4 ] = "C:\\";
      root[ 0 ] = path[ 0 ];
      if( GetDriveType( root ) == DRIVE_CDROM )
         return false;
   }
   return true;
}

// A volume that resolves onto the CD is copied to the working directory and mounted from there; one already
// on a hard drive answers false and the caller mounts it itself.
//@WRITTEN 0x00462468 getResourceFullPath
bool getResourceFullPath( SimManager *manager, const char *name )
{
   char path[ 1024 ];

   SimResource::get( manager )->getFullPath( name, path );
   if( isPathOnFixedDrive( path ) )
      return false;

   CopyFile( path, name, FALSE );
   gSsCopiedVolumeNames.push_back( name );
   SimGame::get()->setDefaultSearchPath( Console->getVariable( "$consoleWorld::defaultSearchPath" ) );
   SimResource::get( manager )->addVolume( name );
   return true;
}

// Undoes getResourceFullPath for one name: dropped from the copied list, unmounted, and the copy deleted.
//@WRITTEN 0x0046253c resolveResourcePath
bool resolveResourcePath( SimManager *manager, const char *name )
{
   bool found = false;
   char path[ 1024 ];

   for( Int32 i = 0; i < gSsCopiedVolumeNames.size(); i++ )
      if( gSsCopiedVolumeNames[ i ] == name )
      {
         found = true;
         gSsCopiedVolumeNames.erase( i );
         break;
      }
   if( !found )
      return false;

   SimResource::get( manager )->getFullPath( name, path );
   if( !isPathOnFixedDrive( path ) )
      return false;

   SimResource::get( manager )->removeVolume( name );
   SetFileAttributes( path, FILE_ATTRIBUTE_NORMAL );
   DeleteFile( path );
   SimGame::get()->setDefaultSearchPath( Console->getVariable( "$consoleWorld::defaultSearchPath" ) );
   return true;
}
