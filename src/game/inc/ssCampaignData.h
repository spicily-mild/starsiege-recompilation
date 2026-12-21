#ifndef _SS_CAMPAIGN_DATA_H_
#define _SS_CAMPAIGN_DATA_H_

#include <ssVehicleQuotaRecord.h>
#include <ssCampaignScriptBlocks.h>

#define SS_CAMPAIGN_PLANET_COUNT 10

// The dynamic Campaign block read by loadCampaignScript.
// The Tribes-era CampaignData derived from GameBaseData has another layout.
class SSCampaignData : public DataBlockManager::DataBlockBase
{
public:
   const char *campaignDirectory;
   const char *name;
   bool usePlanetInv;
   const char *scanX;
   const char *encyclopedia;
   const char *curMission;
   const char *cinematicRec;
   const char *cinematicSmk;
   const char *campaignEndSmk;
   bool  scrambleNextMission;
   SaveGame::Inventory planets[ SS_CAMPAIGN_PLANET_COUNT ];
   SaveGame::Inventory inventory;
   SaveGame::Inventory alternateInventory;
   Int32 unidentifiedTailWord;
   Int32 curDate;
   Int32 techLevel;
   UInt8 isTraining;
   const char *loadedPlanet;
   const char *playerTeam;
   const char *playerRace;

   SSCampaignData();
   void resetSavedGameFields();
   SaveGame::Inventory *findPlanetByName( const char *planetName );
   void setPlanetWeaponQuota( const char *planetName, Int32 index, Int32 value );
   void setPlanetComponentQuota( const char *planetName, Int32 index, Int32 value );
   SSCampaignData *copyProgressFrom( const SSCampaignData *source );
   bool readSavedGameHeader( class StreamIO *stream );
   bool writeSavedGameHeader( class StreamIO *stream ) const;
};



#endif
