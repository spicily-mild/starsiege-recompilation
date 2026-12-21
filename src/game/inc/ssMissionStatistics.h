#ifndef _SS_MISSION_STATISTICS_H_
#define _SS_MISSION_STATISTICS_H_

#include <types.h>
#include <tVector.h>

class SimManager;
class SimObject;

class CampaignDefinitionCount
{
public:
   Int32 definitionTag;
   Int32 count;
   CampaignDefinitionCount() {}
   CampaignDefinitionCount( Int32 tag, Int32 n ) { definitionTag = tag; count = n; }
};

class MissionStatistics
{
public:
   Vector<CampaignDefinitionCount> friendlyDestroyed;
   Vector<CampaignDefinitionCount> hostileDestroyed;

   void clearCounts();                                 // zeroes both lists' sizes
   void recordFriendlyDefinition(Int32 definitionTag);
   void recordHostileDefinition(Int32 definitionTag);
   void recordDestroyedObject(SimManager *manager, Int32 attackerId,
                              SimObject *destroyedObject);
};

// original.  The destroyed-object counts are ONE object in the original image: recordDestroyedObject fills the
// lists and the debrief delegate and loadMissionBrief read and clear the same two lists.
extern MissionStatistics gMissionStatistics;


#endif
