#ifndef _SSSERVERSETTINGS_H_
#define _SSSERVERSETTINGS_H_

//
// The server's match settings: one object in the original, defined in
// PlayerManager.cpp.  The server-side writers are FearCSDelegate::onAdd and saveMapViewAndFlush; the
// reject-reason policy is FearCSDelegate::onConnectionRequested.
//

struct ServerSettings
{
   char   serverName[ 64 ];
   Int32  maxPlayers;               // the cap the count at is tested against: `>=`, so a maximum
   Int32  spawnLimit;
   Int32  fragLimit;
   Int32  missionMinutes;
   Int32  maxTechLevel;             // (IDSIC_MAX_TECH_LEVEL; stripDisallowedLoadout's cap)
   float  maxCombatValue;           // original FSTP float after the console value's integer conversion
   float  maxMass;
   float  teamCombatCap;            // the team combat-value cap
   float  teamMassCap;              // the team mass cap
   bool   teamsEnabled;
   UInt8  dropInAllowed;
   UInt8  allowMixedTech;
   UInt8  allowedTeamMask;
   UInt8  vehicleReserialise;       // (ssConnectAccept.h vehicleReserialise); read by handlePlayerVehicleSelect
   float  worldBoundsX;             // (saveMapViewAndFlush writes both)
   float  worldBoundsY;
};

extern ServerSettings gServerSettings;   // PlayerManager.cpp

#endif
