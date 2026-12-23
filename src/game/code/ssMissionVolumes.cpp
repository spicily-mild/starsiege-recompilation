// The mission-load canvas reset and the volume bookkeeping under it: getSimCanvas and its callees
// pruneDeadSquadPlayers, resolveCurrentMissionPath, getResourceFullPath,
// resolveResourcePath and the CD-drive test isPathOnFixedDrive.  Then the mission
// brief: load, flush, echo, and the destroyed-object counts (one unit with the volumes: the relocation
// table's order of groups their references to the brief's globals as the unit's own).
#include <grdFile.h>   // the original pool starts .dtb .dtf .sae
#include <ssMissionStatistics.h>   // Vector<CampaignDefinitionCount>'s instances before Vector<SSDropPointBlock*>'s
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <simResource.h>
#include <simGuiCanvas.h>
#include <ssCampaignSquadState.h>
#include <ssVehicleClass.h>
#include <ssMissionVolumes.h>
#include <ssVehicleDefClasses.h>
#include <staticBase.h>
#include <shapeGroupRep.h>
#include <ssTeamRelation.h>


extern Vector<const char *> gSsCopiedVolumeNames;

SSMissionBriefInfoBlock *gSsCurrentMissionBrief = 0;
Vector<SSDropPointBlock *> gSsMissionDropPoints;
Vector<SSMissionBriefObjectiveBlock *> gSsPrimaryObjectives;
Vector<SSMissionBriefObjectiveBlock *> gSsSecondaryObjectives;
MissionStatistics gMissionStatistics;
Vector<const char *> gSsMissionVolumeNames;

// Mounts the current mission brief's sound volume (copying it off the CD first when it lives there) and
// drops every volume the earlier mission left mounted or copied.
//@WRITTEN 0x005550f4 resolveCurrentMissionPath
void resolveCurrentMissionPath( SimManager *manager )
{
   StringTableEntry current = 0;
   Int32 i;

   if( gSsCurrentMissionBrief && gSsCurrentMissionBrief->soundVol )
   {
      current = stringTable.insert( gSsCurrentMissionBrief->soundVol, false );
      if( !getResourceFullPath( manager, current ) )
      {
         SimResource::get( manager )->addVolume( current );
         gSsMissionVolumeNames.push_back( current );
      }
   }

   for( i = gSsCopiedVolumeNames.size() - 1; i >= 0; i-- )
      if( current != gSsCopiedVolumeNames[ i ] )
         resolveResourcePath( manager, gSsCopiedVolumeNames[ i ] );

   for( i = gSsMissionVolumeNames.size() - 1; i >= 0; i-- )
      if( current != gSsMissionVolumeNames[ i ] )
      {
         SimResource::get( manager )->removeVolume( gSsMissionVolumeNames[ i ] );
         gSsMissionVolumeNames.erase( i );
      }
}

//@WRITTEN 0x00555238 loadMissionBrief
void loadMissionBrief()
{
   if( gSsCurrentMissionBrief || gSsPrimaryObjectives.size() ||
       gSsSecondaryObjectives.size() )
   {
      Console->printf( "MissionBrief::Info is already loaded, call flush first" );
      return;
   }

   Vector<DataBlockManager::Entry> &dropEntries =
      gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_DROP_POINT ];
   for( Int32 i = 0; i < dropEntries.size(); ++i )
   {
      SSDropPointBlock *dropPoint = static_cast<SSDropPointBlock *>( dropEntries[i].object );
      gSsMissionDropPoints.push_back( dropPoint );
   }

   Vector<DataBlockManager::Entry> &infoEntries =
      gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_MISSION_BRIEF_INFO ];
   if( infoEntries.size() )
      gSsCurrentMissionBrief =
         static_cast<SSMissionBriefInfoBlock *>( infoEntries[0].object );

   Vector<DataBlockManager::Entry> &objectiveEntries =
      gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE ];
   for( Int32 i = 0; i < objectiveEntries.size(); ++i )
   {
      SSMissionBriefObjectiveBlock *objective =
         static_cast<SSMissionBriefObjectiveBlock *>( objectiveEntries[i].object );
      if( objective->isPrimary ) gSsPrimaryObjectives.push_back( objective );
      else gSsSecondaryObjectives.push_back( objective );
   }
   gMissionStatistics.clearCounts();
}

//@WRITTEN 0x00555370 flushMissionBrief
void flushMissionBrief()
{
   gSsCurrentMissionBrief = 0;
   gSsMissionDropPoints.setSize( 0 );
   gSsPrimaryObjectives.setSize( 0 );
   gSsSecondaryObjectives.setSize( 0 );
   gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE );
   gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_MISSION_BRIEF_INFO );
   gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_DROP_POINT );
}

//@WRITTEN 0x00555404 ensureMissionBriefLoaded
void ensureMissionBriefLoaded()
{
   if( gSsPrimaryObjectives.size() + gSsSecondaryObjectives.size() !=
       gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE ].size() )
   {
      gSsCurrentMissionBrief = 0;
      gSsMissionDropPoints.setSize( 0 );
      gSsPrimaryObjectives.setSize( 0 );
      gSsSecondaryObjectives.setSize( 0 );
      loadMissionBrief();
   }
}

//@WRITTEN 0x00555484 echoMissionBrief
void echoMissionBrief()
{
   if( gSsCurrentMissionBrief )
   {
      Console->printf( "MissionBriefInfo title: %s, dateOnMissionEnd: %d",
                       gSsCurrentMissionBrief->title, gSsCurrentMissionBrief->dateOnMissionEnd );
      Console->printf( " Planet:      %s", gSsCurrentMissionBrief->planet );
      Console->printf( " Location:    %s", gSsCurrentMissionBrief->location );
      Console->printf( " Campaign:    %s", gSsCurrentMissionBrief->campaign );
      Console->printf( " Short Desc:  %s", gSsCurrentMissionBrief->shortDesc );
      Console->printf( " Long Desc:   %s", gSsCurrentMissionBrief->longDescRichText );
      Console->printf( " Success:     %s", gSsCurrentMissionBrief->successDescRichText );
      Console->printf( " Failure:     %s", gSsCurrentMissionBrief->failDescRichText );
      Console->printf( " Media:       %s", gSsCurrentMissionBrief->media );
      Console->printf( " Success WAV: %s", gSsCurrentMissionBrief->successWavFile );
      Console->printf( " NextMission: %s", gSsCurrentMissionBrief->nextMission );
      Console->printf( " CinematicRec: %s", gSsCurrentMissionBrief->endCinematicRec ? gSsCurrentMissionBrief->endCinematicRec : "" );
      // stable build: stock tests endCinematicSmk but prints endCinematicRec (the recording's
      // name, or "(null)" when only a Smacker is set); print the Smacker file it labels.
      Console->printf( " CinematicSmk: %s", gSsCurrentMissionBrief->endCinematicSmk ? gSsCurrentMissionBrief->endCinematicSmk : "" );
#line 143
   }
   for( Int32 i = 0; i < gSsPrimaryObjectives.size(); ++i )
   {
      Console->printf( "PrimaryObjetive status: %s", gSsPrimaryObjectives[i]->status );
      Console->printf( " Short Txt:   %s", gSsPrimaryObjectives[i]->shortTxt );
      Console->printf( " Long  Txt:   %s", gSsPrimaryObjectives[i]->longTxt );
      Console->printf( " Bmp:         %s", gSsPrimaryObjectives[i]->bmpName );
   }
   for( Int32 i = 0; i < gSsSecondaryObjectives.size(); ++i )
   {
      Console->printf( "SecondaryObjetive status: %s", gSsSecondaryObjectives[i]->status );
      Console->printf( " Short Txt:   %s", gSsSecondaryObjectives[i]->shortTxt );
      Console->printf( " Long  Txt:   %s", gSsSecondaryObjectives[i]->longTxt );
      Console->printf( " Bmp:         %s", gSsSecondaryObjectives[i]->bmpName );
   }
   for( Int32 i = 0; i < gSsMissionDropPoints.size(); ++i )
   {
      Console->printf( "Drop Point %d: %s", i + 1, gSsMissionDropPoints[i]->name );
      Console->printf( " %s", gSsMissionDropPoints[i]->desc );
   }
}

//@WRITTEN 0x005557b4 MissionStatistics::recordFriendlyDefinition
void MissionStatistics::recordFriendlyDefinition(Int32 definitionTag)
{
   for(int index = 0; index < friendlyDestroyed.size(); ++index)
      if(friendlyDestroyed[index].definitionTag == definitionTag)
      {
         ++friendlyDestroyed[index].count;
         return;
      }
   friendlyDestroyed.push_back(CampaignDefinitionCount( definitionTag, 1 ));
}

//@WRITTEN 0x0055580c MissionStatistics::recordHostileDefinition
void MissionStatistics::recordHostileDefinition(Int32 definitionTag)
{
   for(int index = 0; index < hostileDestroyed.size(); ++index)
      if(hostileDestroyed[index].definitionTag == definitionTag)
      {
         ++hostileDestroyed[index].count;
         return;
      }
   hostileDestroyed.push_back(CampaignDefinitionCount( definitionTag, 1 ));
}

//@WRITTEN 0x00555868 MissionStatistics::recordDestroyedObject
void MissionStatistics::recordDestroyedObject(SimManager *manager, Int32 attackerId,
                                              SimObject *destroyedObject)
{
   UInt8 victimTeam = 0;
   const UInt8 playerTeam = tagStringToMask(gCampaignRoster.campaign->playerTeam, manager);

   if(destroyedObject->getType() & SS_DESTROYED_VEHICLE_TYPE)
   {
      Vehicle *vehicle = static_cast<Vehicle *>(destroyedObject);
      const VehicleDefinition *definition = vehicle->vehicleDefinition;
      victimTeam = (UInt8) vehicle->team;
      if(victimTeam)
      {
         if(teamsHostile(playerTeam, victimTeam))
            recordHostileDefinition(definition->displayNameTag);
         else
            recordFriendlyDefinition(definition->displayNameTag);
      }
   }

   if(destroyedObject->getType() & SimShapeObjectType)
   {
      StaticShape *shape = static_cast<StaticShape *>(destroyedObject);
      victimTeam = shape->teamMask;
      if(victimTeam)
      {
         if(teamsHostile(playerTeam, victimTeam))
            recordHostileDefinition(shape->getDisplayNameTag());
         else
            recordFriendlyDefinition(shape->getDisplayNameTag());
      }
   }

   if(destroyedObject->getType() & SS_DESTROYED_VEHICLE_TYPE)
      if(teamsHostile(playerTeam, victimTeam))
      {
         SimObject *attacker = manager->findObject((SimObjectId)attackerId);
         if(attacker && (attacker->getType() & SimVehicleObjectType))
         {
            Vehicle *vehicle = static_cast<Vehicle *>(attacker);
            Int32 profile = vehicle->aiProfileId;
            if(profile == -1)
               ++gCampaignRoster.player.kills;
            else
               for(int index = SS_CAMPAIGN_PLAYER_SLOT + 1; index <= 3; ++index)
               {
                  if(gCampaignRoster.pilots[index] && profile == gCampaignRoster.pilots[index]->recordId)
                  {
                     ++gCampaignRoster.pilots[index]->kills;
                     return;
                  }
               }
         }
      }
}

//@WRITTEN 0x00555a2c ssClearMissionTagCounts
void MissionStatistics::clearCounts()
{
   friendlyDestroyed.clear();
   hostileDestroyed.clear();
}
