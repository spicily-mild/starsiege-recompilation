#include <grdFile.h>
#include <simAction.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <string.h>
#include <ssCampaignDataBlockRegistry.h>
#include <new.h>
#include <stringTable.h>
#include <campaignState.h>
#include <ssCampaignData.h>
#include <console.h>

DataBlockManager gCampaignDataBlocks;

//@WRITTEN 0x00554280 DataBlockManager::DataBlockManager
DataBlockManager::DataBlockManager()
{
   lastFoundBlock = 0;
   lastFoundName = 0;
}

//@WRITTEN 0x005542ac DataBlockManager::~DataBlockManager
DataBlockManager::~DataBlockManager()
{
   clearAllOwnedCategories();
}

//@WRITTEN 0x005542e8 DataBlockManager::clearOwnedCategory
void DataBlockManager::clearOwnedCategory( Int32 category )
{
   for( Int32 i = 0; i < categories[ category ].size(); ++i )
   {
      ::operator delete( categories[ category ][i].object );
      categories[ category ][i].object = 0;
   }
   categories[ category ].setSize(0);
   lastFoundBlock = 0;
   lastFoundName = 0;
}

//@WRITTEN 0x00554348 DataBlockManager::resetCategory
void DataBlockManager::resetCategory( Int32 category )
{
   for( Int32 i = 0; i < categories[ category ].size(); ++i )
      categories[ category ][i].object = 0;
   categories[ category ].setSize(0);
   lastFoundBlock = 0;
   lastFoundName = 0;
}

// Every category in turn, in order.
//@WRITTEN 0x00554398 DataBlockManager::clearAllOwnedCategories
void DataBlockManager::clearAllOwnedCategories()
{
   for( Int32 category = 0; category < SS_CAMPAIGN_BLOCK_CATEGORY_COUNT; ++category )
      clearOwnedCategory( category );
}

//@WRITTEN 0x005543b0 DataBlockManager::createByTypeId
DataBlockManager::DataBlockBase *DataBlockManager::createByTypeId( Int32 category )
{
   switch( category )
   {
      case SS_CAMPAIGN_BLOCK_SCANX: return new SSScanXEntryBlock;
      case SS_CAMPAIGN_BLOCK_ENCYCLOPEDIA: return new SSEncyclopediaEntryBlock;
      case SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE: return new SSMissionBriefObjectiveBlock;
      case SS_CAMPAIGN_BLOCK_MISSION_BRIEF_INFO: return new SSMissionBriefInfoBlock;
      case SS_CAMPAIGN_BLOCK_PILOT: return new CampaignState;
      case SS_CAMPAIGN_BLOCK_CAMPAIGN: return new SSCampaignData;
      case SS_CAMPAIGN_BLOCK_DROP_POINT: return new SSDropPointBlock;
      case SS_CAMPAIGN_BLOCK_TRAINING_MISSION: return new TrainingMission;
      case SS_CAMPAIGN_BLOCK_IRC_CHANNEL: return new SSIRCChannelBlock;
   }
   return 0;
}

//@WRITTEN 0x00554598 DataBlockManager::addDefinition
void DataBlockManager::addDefinition( const char *name,
                                                Int32 category,
                                                DynamicDataBlockClass *registeredClass )
{
   DataBlockManager::DataBlockBase *existing = findDefinition( name );
   if( existing )
   {
      if( existing->categoryId != category ||
          existing->registeredClass != registeredClass )
         Console->printf( "cannot override block of different types with same name" );
      return;
   }

   DataBlockManager::Entry entry;
   entry.name = stringTable.insert( name, false );
   entry.object = createByTypeId( category );
   entry.object->categoryId = category;
   entry.object->registeredClass = registeredClass;
   categories[ category ].push_back( entry );
}

//@WRITTEN 0x0055463c DataBlockManager::findDefinition
DataBlockManager::DataBlockBase *DataBlockManager::findDefinition( const char *name )
{
   if( !strcmp( name, "" ) )                                     // inline strcmp against
      return 0;

   const char *internedName = stringTable.insert( name, false );
   if( lastFoundBlock && lastFoundName == internedName )
      return lastFoundBlock;

   Int32 index;
   for( Int32 categoryIndex = 0; categoryIndex < SS_CAMPAIGN_SCRIPT_CATEGORY_COUNT; ++categoryIndex )
   {
      for( index = 0; index < categories[ categoryIndex ].size(); ++index )
      {
         if( categories[ categoryIndex ][index].name == internedName )
         {
            lastFoundBlock = categories[ categoryIndex ][index].object;
            lastFoundName = internedName;
            return lastFoundBlock;
         }
      }
   }
   return 0;
}
