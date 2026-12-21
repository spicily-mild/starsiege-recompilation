#ifndef _SS_CAMPAIGN_SQUAD_STATE_H_
#define _SS_CAMPAIGN_SQUAD_STATE_H_

#include <types.h>
#include <PERSIST.H>
#include <ssCampaignData.h>
#include <campaignState.h>
#include <tVector.h>

#define SS_CAMPAIGN_SQUAD_SLOT_COUNT 4
#define SS_CAMPAIGN_PLAYER_SLOT 0
#define SS_CAMPAIGN_SAVE_VERSION 22
extern Int32 ssCampaignSaveVersion;   // a data word the original reader and writer load (not an immediate)
#define SS_CAMPAIGN_SAVE_STRING_BUFFER_BYTES 1024
#define SS_CAMPAIGN_SAVE_DIRECTORY "savedGames"

struct SSCampaignVehicleSnapshot
{
   UInt8 *data;
   Int32 length;
};

struct SSCampaignStringPair
{
   const char *first;
   const char *second;
};

// Typed prefix of the original campaign roster. The saved-game
// reader populates the record lists, slots and snapshots.
class SSCampaignRoster
{
public:
   UInt8 dirty;
   CampaignState player;
   Vector<CampaignState *> records;
   Vector<CampaignState *> otherRecords;
   CampaignState *pilots[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];
   SSCampaignVehicleSnapshot vehicles[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];
   SSCampaignData *campaign;
   UInt8 campaignOwnedByRegistry;
   Vector<SSCampaignStringPair> savedGameNames;
   Vector<const char *> stringEntries;
   SaveGame::Inventory stashVehicleQuota;
   const char *squadLogoPath;           // CampaignEcho prints Squad Logo
   const char *squadName;               // CampaignEcho prints Squad Name
   // A bool.  The loading screen's delegate and ssTriggerCommand negate it into a value;
   // the other sites test it as a byte.
   bool saveGameLoaded;
   UInt8 unidentifiedRosterFlag;

   // A squad mate by slot (1 to 3; 0 is the player), or none.  HudMtrCommand::setCanvasMeetsMinimumResolution
   // passes the slot table's element straight in: the by-value parameter is the value in a register.
   CampaignState *getPilot( Int32 slot ) { return slot < 1 || slot > 3 ? 0 : pilots[ slot ]; }

   SSCampaignRoster();                   // global ctor thunk
   void clear();
   bool readSavedGame( class StreamIO *stream );
   bool writeSavedGame( class StreamIO *stream ) const;
   bool loadSavedGame( const char *name );
   bool saveGame( const char *name );
   void reportSavedGameError( Int32 tag, const char *argument ); // sets Dlg::Error from the tag text and the Win32 last error; this is unused
   void setSquadVehicleFromFile( class SimManager *manager, Int32 slot,
                                 const char *fileName );
   void compactSquadSlots();              // the empty squad slots 1..3 go to the end
   void refillGenericPilots();            // each inactive generic pilot of the roster list takes the first active pilot of the reservoir list
   bool installLoadedCampaign();
   Int32 findRecordIdByName( const char *name ) const;
   CampaignState *findCampaignEntryByField( Int32 recordId );
   Int32 indexOfRecord( const CampaignState *record ) const;
   void bindPilotSlotByRecordId( Int32 slot, Int32 recordId );
   void selectSquadMate( Int32 slot, const char *name );
   void printCampaignInfo() const;
   SSCampaignRoster *copyFrom( const SSCampaignRoster *source );   // a deep copy, as the campaign screens keep one; answers this
   void findVehicleResources( class SimManager *manager, Int32 slot );
   bool loadCampaignScript( const char *campaignDirectory, const char *playerName,
                            const char *headMediaPath, const char *squadName,
                            const char *logoPath, bool training );
   void appendLoadingScreenLine( SSMissionBriefInfoBlock *brief );
   void publishMissionVariables();
   void exportMissionVariables();
};

extern SSCampaignRoster gCampaignRoster;
extern SSCampaignRoster gCampaignScreenRoster;

void freeCampaignVehicleSnapshot( UInt8 *dirty, Int32 slot );
void replaceCampaignVehicleSnapshot( UInt8 *dirty, Int32 slot,
                                       Persistent::Base *vehicle );
class SSMissionBriefInfoBlock;

void buildCampaignDirList( char *dest, int limit );
void formatCampaignDate( Int32 date, char *text );

#endif
