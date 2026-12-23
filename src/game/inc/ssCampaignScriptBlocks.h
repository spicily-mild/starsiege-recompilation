#ifndef _SS_CAMPAIGN_SCRIPT_BLOCKS_H_
#define _SS_CAMPAIGN_SCRIPT_BLOCKS_H_

#include <types.h>
#include <ssCampaignDataBlockRegistry.h>

class SSScanXEntryBlock : public DataBlockManager::DataBlockBase
{
public:
   char *shortTxt;             // loadScanXFile reads the text into it
   char *longTxt;
   Int32 textBlockHeight;      // wrapped line height plus padding
   Int32 textRangeCount;       // file record pair count
   Int32 *textRangeStarts;     // first dword in each pair
   Int32 *textRangeLengths;    // second dword in each pair
   Int32 date;
   Int32 type;
   SSScanXEntryBlock();
   ~SSScanXEntryBlock();
};

class SSEncyclopediaEntryBlock : public DataBlockManager::DataBlockBase
{
public:
   char *timeLineTxt;          // loadEncyclopediaFile reads the text into it
   Int32 textBlockHeight;      // wrapped line height plus padding
   Int32 textRangeCount;       // file record pair count
   Int32 *textRangeStarts;     // first dword in each pair
   Int32 *textRangeLengths;    // second dword in each pair
   char *eventRichTxt;
   Int32 date;
   SSEncyclopediaEntryBlock();
   ~SSEncyclopediaEntryBlock();
};

class SSMissionBriefObjectiveBlock : public DataBlockManager::DataBlockBase
{
public:
   const char *shortTxt;
   const char *longTxt;
   const char *bmpName;
   const char *status;
   UInt8 isPrimary;            // constructor sets 1
   SSMissionBriefObjectiveBlock()
      : shortTxt( 0 ), longTxt( 0 ), bmpName( 0 ), status( 0 ), isPrimary( 1 ) {}
};

class SSMissionBriefInfoBlock : public DataBlockManager::DataBlockBase
{
public:
   const char *title;
   const char *planet;
   const char *location;
   const char *campaign;
   const char *shortDesc;
   const char *longDescRichText;
   const char *successDescRichText;
   const char *failDescRichText;
   const char *successWavFile;
   const char *media;
   Int32 dateOnMissionEnd;
   const char *nextMission;
   bool  scrambleNextMission;
   const char *endCinematicRec;
   const char *endCinematicSmk;
   const char *soundVol;
   UInt8 allowSalvage;              // constructor sets 1
   UInt8 unidentifiedControlFlag;  // constructor clears
   const char *preDebriefRec;
   // is this constructor inlined into the registry's createByTypeId
   SSMissionBriefInfoBlock()
   {
      title = 0; planet = 0; location = 0; campaign = 0; shortDesc = 0;
      longDescRichText = 0; successDescRichText = 0; failDescRichText = 0;
      media = 0; successWavFile = 0; dateOnMissionEnd = 0; nextMission = 0;
      scrambleNextMission = 0; endCinematicRec = 0; endCinematicSmk = 0;
      soundVol = 0; allowSalvage = 1; unidentifiedControlFlag = 0;
      preDebriefRec = 0;
   }
};

class SSDropPointBlock : public DataBlockManager::DataBlockBase
{
public:
   const char *name;
   const char *desc;
   SSDropPointBlock() : name( 0 ), desc( 0 ) {}
};

class TrainingMission : public DataBlockManager::DataBlockBase
{
public:
   const char *name;
   const char *desc;
   const char *bmp;
   const char *playerVeh;
   const char *squadMate[ 3 ];
   const char *squadMateVeh[ 3 ];
   TrainingMission();
};

class SSIRCChannelBlock : public DataBlockManager::DataBlockBase
{
public:
   const char *name;           // not initialized by original factory
   const char *topic;          // not initialized by original factory
};


#endif
