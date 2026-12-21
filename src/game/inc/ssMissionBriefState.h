#ifndef _SS_MISSION_BRIEF_STATE_H_
#define _SS_MISSION_BRIEF_STATE_H_

#include <ssCampaignScriptBlocks.h>
#include <tVector.h>


extern SSMissionBriefInfoBlock *gSsCurrentMissionBrief;
extern Vector<SSDropPointBlock *> gSsMissionDropPoints;
extern Vector<SSMissionBriefObjectiveBlock *> gSsPrimaryObjectives;
extern Vector<SSMissionBriefObjectiveBlock *> gSsSecondaryObjectives;
extern Vector<const char *> gSsMissionVolumeNames;

void loadMissionBrief();
void flushMissionBrief();
void ensureMissionBriefLoaded();
void echoMissionBrief();

#endif
