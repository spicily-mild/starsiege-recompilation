#ifndef _SS_MISSION_VOLUMES_H_
#define _SS_MISSION_VOLUMES_H_

// ssMissionVolumes.cpp: the mission-load canvas reset and the volume bookkeeping under it.
class SimManager;

extern Int32 gSsCanvasEpoch;

bool isPathOnFixedDrive( const char *path );
bool getResourceFullPath( SimManager *manager, const char *name );
bool resolveResourcePath( SimManager *manager, const char *name );
void pruneDeadSquadPlayers();
void resolveCurrentMissionPath( SimManager *manager );
void getSimCanvas( bool flushCampaign );

#endif
