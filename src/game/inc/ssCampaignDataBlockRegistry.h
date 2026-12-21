#ifndef _SS_CAMPAIGN_DATA_BLOCK_REGISTRY_H_
#define _SS_CAMPAIGN_DATA_BLOCK_REGISTRY_H_

#include <tVector.h>
#include <types.h>
#include <dynamicDataBlockClass.h>

#define SS_CAMPAIGN_BLOCK_CATEGORY_COUNT 9
#define SS_CAMPAIGN_SCRIPT_CATEGORY_COUNT 9
#define SS_CAMPAIGN_BLOCK_SCANX 0
#define SS_CAMPAIGN_BLOCK_ENCYCLOPEDIA 1
#define SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE 2
#define SS_CAMPAIGN_BLOCK_MISSION_BRIEF_INFO 3
#define SS_CAMPAIGN_BLOCK_PILOT 4
#define SS_CAMPAIGN_BLOCK_CAMPAIGN 5
#define SS_CAMPAIGN_BLOCK_DROP_POINT 6
#define SS_CAMPAIGN_BLOCK_TRAINING_MISSION 7
#define SS_CAMPAIGN_BLOCK_IRC_CHANNEL 8

// Original manager (Tribes' DataBlockManager, whose categories end with "IRC Channel" too).
// Its constructor builds nine Vector<entry>(5) members; the later globals before the roster
// have other owners.
class DataBlockManager
{
public:
   // All nine original script block constructors initialize this 12-byte header (the type descriptor
   // "DataBlockManager::DataBlockBase", is the base of SaveGame::Inventory's).
   // addDefinition installs category and registered class at +4/+8.
   class DataBlockBase
   {
   public:
      UInt8 definitionActive;
      Int32 categoryId;
      DynamicDataBlockClass *registeredClass;

      DataBlockBase()
         : definitionActive( 0 ), categoryId( -1 ), registeredClass( 0 ) {}
   };

   struct Entry
   {
      const char *name;
      DataBlockBase *object;
   };

   DataBlockBase *lastFoundBlock;                          // lookup cache
   const char *lastFoundName;                             // lookup cache
   Vector<Entry> categories[ SS_CAMPAIGN_BLOCK_CATEGORY_COUNT ];

   DataBlockManager();
   ~DataBlockManager();
   void resetCategory( Int32 category );
   void clearOwnedCategory( Int32 category );
   void clearAllOwnedCategories();
   DataBlockBase *findDefinition( const char *name );
   DataBlockBase *createByTypeId( Int32 category );
   void addDefinition( const char *name, Int32 category,
                       DynamicDataBlockClass *registeredClass );
};

extern DataBlockManager gCampaignDataBlocks;

#include <ssCampaignScriptBlocks.h>


#endif
