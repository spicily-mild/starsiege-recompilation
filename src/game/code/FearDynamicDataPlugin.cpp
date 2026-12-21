#include <grdFile.h>
#include <simAction.h>
//----------------------------------------------------------------------------
// Description:   Original dynamic data plugin
//
// $Workfile$     FearDynamicDataPlugin.cpp
// $Revision$     1.0
// $Author  $     Robert Mobbs (robertm@dynamix.com)
// $Modtime $     04/11/98
//
// Copyright (c) 1998 Dynamix Incorporated.  All rights reserved
//----------------------------------------------------------------------------

#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <FearDynamicDataPlugin.h>


#include <ssCampaignSquadState.h>
#include <ssDynamicDataCollections.h>
#include <ssMissionBriefState.h>

//----------------------------------------------------------------------------

static const char *getDataTypeString(void *dptr);
static const char *getDataTypeString(void *dptr);
static const char *getDataTypeInt(void *dptr);
static const char *getDataTypeFloat(void *dptr);
static const char *getDataTypeBool(void *dptr);
static const char *getDataTypePoint3F(void *dptr);
static const char *getDataTypeColorF(void *dptr);
static void setDataTypeString(void *dptr, int argc, const char **argv);
static void setDataTypeCaseString(void *dptr, int argc, const char **argv);
static void setDataTypeInt(void *dptr, int argc, const char **argv);
static void setDataTypeFloat(void *dptr, int argc, const char **argv);
static void setDataTypeBool(void *dptr, int argc, const char **argv);
static void setDataTypePoint3F(void *dptr, int argc, const char **argv);
static void setDataTypeColorF(void *dptr, int argc, const char **argv);

DynamicDataPlugin::DynamicDataPlugin() : tempFields(5)
{
   classes = NULL;
   curClass = NULL;
   currentFieldRank = -1;
}

//----------------------------------------------------------------------------

#define	Offset(x,cls) (int)&(((cls *)0)->x)

//----------------------------------------------------------------------------

Int32 ssDynamicClassFileVersion = 2;

DynamicDataBlockClass *DynamicDataPlugin::classes = NULL;

DynamicDataPlugin::~DynamicDataPlugin()
{
   while(classes)
   {
      DynamicDataBlockClass *next = classes->nextClass;
      delete [] classes->fieldTable;
      delete classes;
      classes = next;
   }
   classes = NULL;
   delete curClass;
   
}

// init is called when the plugin is added to the game
//@WRITTEN 0x00551b5c DynamicDataPlugin::init
void DynamicDataPlugin::init()
{
   Parent::init();
   console->printf("DynamicDataPlugin");
   console->addCommand( DynDataWriteObject, "dynDataWriteObject", this );
   console->addCommand( DynDataReadObject, "dynDataReadObject", this );
   console->addCommand( DynDataWriteClassType, "dynDataWriteClassType", this );
   console->addCommand( DynDataReadClassType, "dynDataReadClassType", this );
   console->addCommand( ScanXLoad, "scanXLoad", this );
   console->addCommand( ScanXWrite, "scanXWrite", this );
   console->addCommand( ScanXFlush, "scanXFlush", this );
   console->addCommand( ScanXEcho, "scanXEcho", this );
   console->addCommand( EncyclopediaLoad, "EncyclopediaLoad", this );
   console->addCommand( EncyclopediaWrite, "EncyclopediaWrite", this );
   console->addCommand( EncyclopediaFlush, "EncyclopediaFlush", this );
   console->addCommand( EncyclopediaEcho, "EncyclopediaEcho", this );
   console->addCommand( MissionBriefLoad, "MissionBriefLoad", this );
   console->addCommand( MissionBriefFlush, "MissionBriefFlush", this );
   console->addCommand( MissionBriefEcho, "MissionBriefEcho", this );
   console->addCommand( CampaignLoad, "CampaignLoad", this );
   console->addCommand( CampaignEcho, "CampaignEcho", this );
   console->addCommand( GameLoad, "GameLoad", this );
   console->addCommand( GameSave, "GameSave", this );
   console->addCommand( GameSetSquadMate, "GameSetSquadMate", this );
   console->addCommand( GameSetVehicle, "GameSetVehicle", this );
   console->addCommand( FlushPilots, "FlushPilots", this );
   Console->addDataManager(this);

   dataFieldManager.registerType(TypeString, sizeof(const char *), getDataTypeString, setDataTypeString);
   dataFieldManager.registerType(TypeCaseString, sizeof(const char *), getDataTypeString, setDataTypeCaseString);
   dataFieldManager.registerType(TypeInt, sizeof(int), getDataTypeInt,  setDataTypeInt);
   dataFieldManager.registerType(TypeFloat, sizeof(float), getDataTypeFloat,  setDataTypeFloat);
   dataFieldManager.registerType(TypeBool, sizeof(bool), getDataTypeBool,  setDataTypeBool);
   dataFieldManager.registerType(TypePoint3F, sizeof(Point3F), getDataTypePoint3F,  setDataTypePoint3F);
   dataFieldManager.registerType(TypeColorF, sizeof(ColorF), getDataTypeColorF,  setDataTypeColorF);

   // register all the persist classes
   Persistent::AbstractTaggedClass::initPersistFields();

   // The original registers nine script block classes in this order.
   registerClassBegin("ScanXEntry", NULL, SS_CAMPAIGN_BLOCK_SCANX);
   registerData("shortTxt", TypeString, Offset(shortTxt, SSScanXEntryBlock));
   registerData("longTxt", TypeString, Offset(longTxt, SSScanXEntryBlock));
   registerData("date", TypeInt, Offset(date, SSScanXEntryBlock));
   registerData("type", TypeInt, Offset(type, SSScanXEntryBlock));
   registerClassEnd();

   registerClassBegin("EncyclopediaEntry", NULL, SS_CAMPAIGN_BLOCK_ENCYCLOPEDIA);
   registerData("timeLineTxt", TypeString, Offset(timeLineTxt, SSEncyclopediaEntryBlock));
   registerData("eventRichTxt", TypeString, Offset(eventRichTxt, SSEncyclopediaEntryBlock));
   registerData("date", TypeInt, Offset(date, SSEncyclopediaEntryBlock));
   registerClassEnd();

   registerClassBegin("MissionBriefObjective", NULL, SS_CAMPAIGN_BLOCK_MISSION_BRIEF_OBJECTIVE);
   registerData("isPrimary", TypeBool, Offset(isPrimary, SSMissionBriefObjectiveBlock));
   registerData("status", TypeString, Offset(status, SSMissionBriefObjectiveBlock));
   registerData("shortTxt", TypeString, Offset(shortTxt, SSMissionBriefObjectiveBlock));
   registerData("longTxt", TypeString, Offset(longTxt, SSMissionBriefObjectiveBlock));
   registerData("bmpName", TypeString, Offset(bmpName, SSMissionBriefObjectiveBlock));
   registerClassEnd();

   registerClassBegin("MissionBriefInfo", NULL, SS_CAMPAIGN_BLOCK_MISSION_BRIEF_INFO);
   registerData("campaign", TypeString, Offset(campaign, SSMissionBriefInfoBlock));
   registerData("title", TypeString, Offset(title, SSMissionBriefInfoBlock));
   registerData("planet", TypeString, Offset(planet, SSMissionBriefInfoBlock));
   registerData("location", TypeString, Offset(location, SSMissionBriefInfoBlock));
   registerData("shortDesc", TypeString, Offset(shortDesc, SSMissionBriefInfoBlock));
   registerData("longDescRichText", TypeString, Offset(longDescRichText, SSMissionBriefInfoBlock));
   registerData("successDescRichText", TypeString, Offset(successDescRichText, SSMissionBriefInfoBlock));
   registerData("failDescRichText", TypeString, Offset(failDescRichText, SSMissionBriefInfoBlock));
   registerData("media", TypeString, Offset(media, SSMissionBriefInfoBlock));
   registerData("successWavFile", TypeString, Offset(successWavFile, SSMissionBriefInfoBlock));
   registerData("nextMission", TypeString, Offset(nextMission, SSMissionBriefInfoBlock));
   registerData("endCinematicRec", TypeString, Offset(endCinematicRec, SSMissionBriefInfoBlock));
   registerData("endCinematicSmk", TypeString, Offset(endCinematicSmk, SSMissionBriefInfoBlock));
   registerData("preDebriefRec", TypeString, Offset(preDebriefRec, SSMissionBriefInfoBlock));
   registerData("dateOnMissionEnd", TypeInt, Offset(dateOnMissionEnd, SSMissionBriefInfoBlock));
   registerData("soundVol", TypeString, Offset(soundVol, SSMissionBriefInfoBlock));
   registerData("scrambleNextMission", TypeBool, Offset(scrambleNextMission, SSMissionBriefInfoBlock));
   registerData("allowSalvage", TypeBool, Offset(allowSalvage, SSMissionBriefInfoBlock));
   registerClassEnd();

   registerClassBegin("DropPoint", NULL, SS_CAMPAIGN_BLOCK_DROP_POINT);
   registerData("name", TypeString, Offset(name, SSDropPointBlock));
   registerData("desc", TypeString, Offset(desc, SSDropPointBlock));
   registerClassEnd();

   registerClassBegin("Pilot", NULL, SS_CAMPAIGN_BLOCK_PILOT);
   registerData("id", TypeInt, Offset(recordId, CampaignState));
   registerData("name", TypeString, Offset(name, CampaignState));
   registerData("headMedia", TypeString, Offset(headMedia, CampaignState));
   registerData("race", TypeString, Offset(race, CampaignState));
   registerData("personality", TypeString, Offset(personality, CampaignState));
   registerData("bioRichText", TypeString, Offset(bioRichText, CampaignState));
   registerData("combatDrops", TypeInt, Offset(combatDrops, CampaignState));
   registerData("kills", TypeInt, Offset(kills, CampaignState));
   registerData("generic", TypeBool, Offset(generic, CampaignState));
   registerData("isGenericReservoir", TypeBool, Offset(isGenericReservoir, CampaignState));
   registerData("birthDate", TypeString, Offset(birthDate, CampaignState));
   registerData("age", TypeString, Offset(age, CampaignState));
   registerData("planetOfBirth", TypeString, Offset(planetOfBirth, CampaignState));
   registerData("assessment", TypeString, Offset(assessment, CampaignState));
   registerData("occupation", TypeString, Offset(occupation, CampaignState));
   registerData("affiliation", TypeString, Offset(affiliation, CampaignState));
   registerData("primaryRedactorConcern", TypeString, Offset(primaryRedactorConcern, CampaignState));
   registerData("callsign", TypeString, Offset(callsign, CampaignState));
   registerData("skill", TypeFloat, Offset(aiFactors[SS_PILOT_AI_skill], CampaignState));
   registerData("accuracy", TypeFloat, Offset(aiFactors[SS_PILOT_AI_accuracy], CampaignState));
   registerData("aggressiveness", TypeFloat, Offset(aiFactors[SS_PILOT_AI_aggressiveness], CampaignState));
   registerData("activateDist", TypeFloat, Offset(aiFactors[SS_PILOT_AI_activateDist], CampaignState));
   registerData("deactivateBuff", TypeFloat, Offset(aiFactors[SS_PILOT_AI_deactivateBuff], CampaignState));
   registerData("targetFreq", TypeFloat, Offset(aiFactors[SS_PILOT_AI_targetFreq], CampaignState));
   registerData("trackFreq", TypeFloat, Offset(aiFactors[SS_PILOT_AI_trackFreq], CampaignState));
   registerData("fireFreq", TypeFloat, Offset(aiFactors[SS_PILOT_AI_fireFreq], CampaignState));
   registerData("LOSFreq", TypeFloat, Offset(aiFactors[SS_PILOT_AI_LOSFreq], CampaignState));
   registerData("orderFreq", TypeFloat, Offset(aiFactors[SS_PILOT_AI_orderFreq], CampaignState));
   registerData("soundVolName", TypeString, Offset(soundVolName, CampaignState));
   registerData("CR1", TypeString, Offset(quickChat[SS_PILOT_CHAT_CR1], CampaignState));
   registerData("CR2", TypeString, Offset(quickChat[SS_PILOT_CHAT_CR2], CampaignState));
   registerData("GN1", TypeString, Offset(quickChat[SS_PILOT_CHAT_GN1], CampaignState));
   registerData("GN2", TypeString, Offset(quickChat[SS_PILOT_CHAT_GN2], CampaignState));
   registerData("GN3", TypeString, Offset(quickChat[SS_PILOT_CHAT_GN3], CampaignState));
   registerData("GN4", TypeString, Offset(quickChat[SS_PILOT_CHAT_GN4], CampaignState));
   registerData("AT1", TypeString, Offset(quickChat[SS_PILOT_CHAT_AT1], CampaignState));
   registerData("AT2", TypeString, Offset(quickChat[SS_PILOT_CHAT_AT2], CampaignState));
   registerData("GD1", TypeString, Offset(quickChat[SS_PILOT_CHAT_GD1], CampaignState));
   registerData("GD2", TypeString, Offset(quickChat[SS_PILOT_CHAT_GD2], CampaignState));
   registerData("FM1", TypeString, Offset(quickChat[SS_PILOT_CHAT_FM1], CampaignState));
   registerData("FM2", TypeString, Offset(quickChat[SS_PILOT_CHAT_FM2], CampaignState));
   registerData("RE1", TypeString, Offset(quickChat[SS_PILOT_CHAT_RE1], CampaignState));
   registerData("RE2", TypeString, Offset(quickChat[SS_PILOT_CHAT_RE2], CampaignState));
   registerData("GO1", TypeString, Offset(quickChat[SS_PILOT_CHAT_GO1], CampaignState));
   registerData("GO2", TypeString, Offset(quickChat[SS_PILOT_CHAT_GO2], CampaignState));
   registerData("AW1", TypeString, Offset(quickChat[SS_PILOT_CHAT_AW1], CampaignState));
   registerData("HF1", TypeString, Offset(quickChat[SS_PILOT_CHAT_HF1], CampaignState));
   registerData("FW1", TypeString, Offset(quickChat[SS_PILOT_CHAT_FW1], CampaignState));
   registerData("FW2", TypeString, Offset(quickChat[SS_PILOT_CHAT_FW2], CampaignState));
   registerData("SD1", TypeString, Offset(quickChat[SS_PILOT_CHAT_SD1], CampaignState));
   registerData("SU1", TypeString, Offset(quickChat[SS_PILOT_CHAT_SU1], CampaignState));
   registerData("CC1", TypeString, Offset(quickChat[SS_PILOT_CHAT_CC1], CampaignState));
   registerData("CC2", TypeString, Offset(quickChat[SS_PILOT_CHAT_CC2], CampaignState));
   registerData("CC3", TypeString, Offset(quickChat[SS_PILOT_CHAT_CC3], CampaignState));
   registerData("CC4", TypeString, Offset(quickChat[SS_PILOT_CHAT_CC4], CampaignState));
   registerData("VB1", TypeString, Offset(quickChat[SS_PILOT_CHAT_VB1], CampaignState));
   registerData("VB2", TypeString, Offset(quickChat[SS_PILOT_CHAT_VB2], CampaignState));
   registerData("VD1", TypeString, Offset(quickChat[SS_PILOT_CHAT_VD1], CampaignState));
   registerData("VD2", TypeString, Offset(quickChat[SS_PILOT_CHAT_VD2], CampaignState));
   registerData("HT1", TypeString, Offset(quickChat[SS_PILOT_CHAT_HT1], CampaignState));
   registerData("TS1", TypeString, Offset(quickChat[SS_PILOT_CHAT_TS1], CampaignState));
   registerData("TD1", TypeString, Offset(quickChat[SS_PILOT_CHAT_TD1], CampaignState));
   registerData("TD2", TypeString, Offset(quickChat[SS_PILOT_CHAT_TD2], CampaignState));
   registerData("FU1", TypeString, Offset(quickChat[SS_PILOT_CHAT_FU1], CampaignState));
   registerData("FU2", TypeString, Offset(quickChat[SS_PILOT_CHAT_FU2], CampaignState));
   registerData("WT1", TypeString, Offset(quickChat[SS_PILOT_CHAT_WT1], CampaignState));
   registerData("GC1", TypeString, Offset(quickChat[SS_PILOT_CHAT_GC1], CampaignState));
   registerData("GC2", TypeString, Offset(quickChat[SS_PILOT_CHAT_GC2], CampaignState));
   registerData("GC3", TypeString, Offset(quickChat[SS_PILOT_CHAT_GC3], CampaignState));
   registerData("GC4", TypeString, Offset(quickChat[SS_PILOT_CHAT_GC4], CampaignState));
   registerData("AM1", TypeString, Offset(quickChat[SS_PILOT_CHAT_AM1], CampaignState));
   registerData("AM2", TypeString, Offset(quickChat[SS_PILOT_CHAT_AM2], CampaignState));
   registerData("VI1", TypeString, Offset(quickChat[SS_PILOT_CHAT_VI1], CampaignState));
   registerData("DC1", TypeString, Offset(quickChat[SS_PILOT_CHAT_DC1], CampaignState));
   registerClassEnd();

   registerClassBegin("Campaign", NULL, SS_CAMPAIGN_BLOCK_CAMPAIGN);
   registerData("name", TypeString, Offset(name, SSCampaignData));
   registerData("usePlanetInv", TypeBool, Offset(usePlanetInv, SSCampaignData));
   registerData("scanX", TypeString, Offset(scanX, SSCampaignData));
   registerData("encyclopedia", TypeString, Offset(encyclopedia, SSCampaignData));
   registerData("curMission", TypeString, Offset(curMission, SSCampaignData));
   registerData("curDate", TypeInt, Offset(curDate, SSCampaignData));
   registerData("techLevel", TypeInt, Offset(techLevel, SSCampaignData));
   registerData("playerTeam", TypeString, Offset(playerTeam, SSCampaignData));
   registerData("playerRace", TypeString, Offset(playerRace, SSCampaignData));
   registerData("cinematicRec", TypeString, Offset(cinematicRec, SSCampaignData));
   registerData("cinematicSmk", TypeString, Offset(cinematicSmk, SSCampaignData));
   registerData("campaignEndSmk", TypeString, Offset(campaignEndSmk, SSCampaignData));
   registerClassEnd();

   registerClassBegin("TrainingMission", NULL, SS_CAMPAIGN_BLOCK_TRAINING_MISSION);
   registerData("desc", TypeString, Offset(desc, TrainingMission));
   registerData("name", TypeString, Offset(name, TrainingMission));
   registerData("bmp", TypeString, Offset(bmp, TrainingMission));
   registerData("playerVeh", TypeString, Offset(playerVeh, TrainingMission));
   registerData("squadMate1", TypeString, Offset(squadMate[0], TrainingMission));
   registerData("squadMateVeh1", TypeString, Offset(squadMateVeh[0], TrainingMission));
   registerData("squadMate2", TypeString, Offset(squadMate[1], TrainingMission));
   registerData("squadMateVeh2", TypeString, Offset(squadMateVeh[1], TrainingMission));
   registerData("squadMate3", TypeString, Offset(squadMate[2], TrainingMission));
   registerData("squadMateVeh3", TypeString, Offset(squadMateVeh[2], TrainingMission));
   registerClassEnd();

   registerClassBegin("IRCChannel", NULL, SS_CAMPAIGN_BLOCK_IRC_CHANNEL);
   registerData("name", TypeString, Offset(name, SSIRCChannelBlock));
   registerData("topic", TypeString, Offset(topic, SSIRCChannelBlock));
   registerClassEnd();
}


// Both calls pass the same font and distinct text widths
// and bottom padding values to the two collection writers.
#define SS_SCANX_EXPORT_LINE_WIDTH 0x95
#define SS_SCANX_EXPORT_BOTTOM_PADDING 0x10
#define SS_ENCYCLOPEDIA_EXPORT_LINE_WIDTH 0x85
#define SS_ENCYCLOPEDIA_EXPORT_BOTTOM_PADDING 8

//@WRITTEN 0x005528fc DynamicDataPlugin::consoleCallback
const char *DynamicDataPlugin::consoleCallback( CMDConsole *, int id,
                                                 int argc, const char *argv[] )
{
   switch( id )
   {
      case DynDataWriteObject:
         if( argc != 3 ) { console->printf( "dynDataWriteObject(<objectName>, <fileName>);" ); return "False"; }
         { FileWStream file( argv[2], true ); writeObjectByName( file, argv[1] ); file.close(); return "True"; }
      case DynDataReadObject:
         if( argc != 3 ) { console->printf( "dynDataReadObject(<objectName>, <fileName>);" ); return "False"; }
         { FileRStream file( argv[2] ); readObjectByName( file, argv[1] ); file.close(); return "True"; }
      case DynDataWriteClassType:
         if( argc != 3 ) { console->printf( "dynDataWriteClassType(className, <fileName>);" ); return "False"; }
         { DynamicDataBlockClass *record;
           for( record = classes; record; record = record->nextClass )
              if( !stricmp( record->className, argv[1] ) ) break;
           if( !record ) { console->printf( "could not find class type: %s", argv[1] ); return "False"; }
           FileWStream file( argv[2], true ); writeClassType( file, record->dbmClass ); file.close(); return "True"; }
      case DynDataReadClassType:
         if( argc != 2 ) { console->printf( "dynDataReadClassType(<fileName>);" ); return "False"; }
         { FileRStream file( argv[1] ); readClassType( file ); file.close(); return "True"; }
      case ScanXLoad:
         if( argc != 2 ) { console->printf( "scanXLoad(<filename>)" ); return "False"; }
         loadScanXFile( argv[1] ); return "True";
      case ScanXWrite:
         if( argc != 2 ) { console->printf( "scanXWrite(<dest filename>" ); return "False"; }
         writeScanXFile( argv[1], IDFNT_LUCIDA_9_2, SS_SCANX_EXPORT_LINE_WIDTH,
                           SS_SCANX_EXPORT_BOTTOM_PADDING ); return "True";
      case ScanXFlush:
         if( argc != 1 ) { console->printf( "scanXFlush()" ); return "False"; }
         flushScanX(); return "True";
      case ScanXEcho:
         if( argc != 1 ) { console->printf( "scanXEcho()" ); return "False"; }
         echoScanX(); return "True";
      case EncyclopediaLoad:
         if( argc != 2 ) { console->printf( "EncyclopediaLoad(<filename>)" ); return "False"; }
         loadEncyclopediaFile( argv[1] ); return "True";
      case EncyclopediaWrite:
         if( argc != 2 ) { console->printf( "encyclopediaWrite(<dest filename>" ); return "False"; }
         writeEncyclopediaFile( argv[1], IDFNT_LUCIDA_9_2,
                                  SS_ENCYCLOPEDIA_EXPORT_LINE_WIDTH,
                                  SS_ENCYCLOPEDIA_EXPORT_BOTTOM_PADDING ); return "True";
      case EncyclopediaFlush:
         if( argc != 1 ) { console->printf( "EncyclopediaFlush()" ); return "False"; }
         flushEncyclopedia(); return "True";
      case EncyclopediaEcho:
         if( argc != 1 ) { console->printf( "EncyclopediaEcho()" ); return "False"; }
         echoEncyclopedia(); return "True";
      case MissionBriefLoad:
         if( argc != 1 ) { console->printf( "MissionBriefLoad()" ); return "False"; }
         loadMissionBrief(); return "True";
      case MissionBriefFlush:
         if( argc != 1 ) { console->printf( "MissionBriefFlush()" ); return "False"; }
         flushMissionBrief(); return "True";
      case MissionBriefEcho:
         if( argc != 1 ) { console->printf( "MissionBriefEcho()" ); return "False"; }
         echoMissionBrief(); return "True";
      case CampaignLoad:
         if( argc != 3 ) { console->printf( "CampaignLoad(<campaign>,<playerName>)" ); return "False"; }
         gCampaignRoster.loadCampaignScript( argv[1], argv[2], "", "", "", false ); return "True";
      case CampaignEcho:
         if( argc != 1 ) { console->printf( "CampaignEcho()" ); return "False"; }
         gCampaignRoster.printCampaignInfo(); return "True";
      case GameSave:
         if( argc != 2 ) { console->printf( "gameSave(<filename>)" ); return "False"; }
         if( !gCampaignRoster.saveGame( argv[1] ) )
         { Console->printf( "Could not save game.  Write protected?" ); return "False"; }
         return "True";
      case GameLoad:
         if( argc != 2 ) { console->printf( "gameLoad(<filename>)" ); return "False"; }
         if( !gCampaignRoster.loadSavedGame( argv[1] ) )
         { Console->printf( "Could not load game." ); return "False"; }
         if( !gCampaignRoster.installLoadedCampaign() )
         { Console->printf( "Could not install campaign." ); return "False"; }
         return "True";
      // The original arms below hold argv[1] in a register of their own before the atol call (one callee-saved register, then another);
      // `slot` is that register.  GameSave/GameLoad report failures on the global Console, not this->console.
      case GameSetSquadMate:
         if( argc != 3 ) { console->printf( "gameSetSquadMate(<1-3>, <name of pilot>)" ); return "False"; }
         { const char *slot; gCampaignRoster.selectSquadMate( atol( slot = argv[1] ), argv[2] ); } return "True";
      case GameSetVehicle:
         if( argc != 3 )
         { console->printf( "gameSetVehicle(<0-3>, <*.fvh or *.veh>)" );
           console->printf( "  0 => player, 1-3 => squadmate" ); return "False"; }
         { const char *slot; gCampaignRoster.setSquadVehicleFromFile( manager, atol( slot = argv[1] ), argv[2] ); } return "True";
      case FlushPilots:
         if( argc != 1 ) { console->printf( "FlushPilots()" ); return "False"; }
         gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_PILOT ); return "True";
      default: return "False";
   }
}

//----------------------------------------------------------------------------

void DynamicDataPlugin::registerClassBegin(const char *className, const char *superClassName, int dbmType)
{
   AssertFatal(tempFields.size() == 0 && !curClass, "Must call registerClassEnd before beginning a new one.");
   curClass = new DynamicDataBlockClass;
   curClass->className = stringTable.insert(className);
   curClass->dbmClass = dbmType;
   currentFieldRank = -1;
   if(superClassName)
   {
      superClassName = stringTable.insert(superClassName);
      DynamicDataBlockClass *walk = classes;
      while(walk)
      {
         if(walk->className == superClassName)
            break;
         walk = walk->nextClass;
      }
      AssertFatal(walk != NULL, "Invalid superclass!");
      int i;
      for(i = 0; i < walk->fieldTableSize; i++)
      {
         if(walk->fieldTable[i].fieldName)
         {
            tempFields.push_back(walk->fieldTable[i]);
            if( currentFieldRank < walk->fieldTable[i].ranking )
               currentFieldRank = walk->fieldTable[i].ranking;
         }
      }
   }
}

void DynamicDataPlugin::registerClassEnd()
{
   AssertFatal(curClass != NULL, "registerClassBegin must be called first!");
   
   curClass->nextClass = classes;
   classes = curClass;
   
   int size = tempFields.size() * 2 + 1;
   curClass->fieldTable = new Persistent::AbstractTaggedClass::Field[size];
   int i;
   curClass->fieldTableSize = size;
   for(i = 0; i < size; i++)
   {
      curClass->fieldTable[i].fieldName = NULL;
      curClass->fieldTable[i].ranking = -1;
   }
   for(i = 0; i < tempFields.size(); i++) {
      int startIndex = (((DWORD) tempFields[i].fieldName) >> 2) % size;
      while(curClass->fieldTable[startIndex].fieldName) {
         startIndex++;
         if(startIndex >= size)
            startIndex = 0;
      }
      curClass->fieldTable[startIndex] = tempFields[i];
   }
   curClass = NULL;
   tempFields.setSize(0);
}

//----------------------------------------------------------------------------

void DynamicDataPlugin::registerData(const char *fieldName, int type, int offset, int elementCount)
{
   Persistent::AbstractTaggedClass::Field temp;
   temp.fieldName = stringTable.insert(fieldName);
   temp.type = type;
   temp.elementCount = elementCount;
   temp.offset = offset;
   temp.ranking = ++currentFieldRank;
   tempFields.push_back(temp);
}

//----------------------------------------------------------------------------

//@WRITTEN 0x005531dc DynamicDataPlugin::declareDataBlock
void DynamicDataPlugin::declareDataBlock(StringTableEntry className, StringTableEntry objectName)
{
   DynamicDataBlockClass *temp = classes;
   while(temp) {
      if(temp->className == className)
         break;
      temp = temp->nextClass;
   }
   if(!temp) {
      Console->printf("Unknown class %s", className);
      return;
   }

   gCampaignDataBlocks.addDefinition(objectName, temp->dbmClass, temp);
}

//@WRITTEN 0x0055321c DynamicDataPlugin::getDataField
const char *DynamicDataPlugin::getDataField(StringTableEntry objectName, StringTableEntry slotName, const char *array)
{
   const char *field;
   if(!array)
      field = slotName;
   else
   {
      char buf[512];
      strcpy(buf, slotName);
      strcat(buf, array);
      field = stringTable.insert(buf);
   }

   if(objectName)
   {
      // see if it's a game base
      SimObject *obj = manager->findObject(objectName);
      if(obj)
         return obj->getFieldValue(field);
   }
   DataBlockManager::DataBlockBase *dat = gCampaignDataBlocks.findDefinition(objectName);
   if(!dat)
   {
      Console->printf("Could not locate object: %s", objectName);
      return "False";
   }
   DynamicDataBlockClass *cls = dat->registeredClass;
   if(!cls)
      return "False";
   int startIndex = (((DWORD) slotName) >> 2) % cls->fieldTableSize;
   while(cls->fieldTable[startIndex].fieldName != slotName)
   {
      if(!cls->fieldTable[startIndex].fieldName)
      {
         Console->printf("object: \"%s\" does not have a field: \"%s\"", objectName, slotName);
         return "False";
      }
      startIndex++;
      if(startIndex >= cls->fieldTableSize)
         startIndex = 0;
   }
   int array1 = array ? atoi(array) : -1;
   Persistent::AbstractTaggedClass::Field &fld = cls->fieldTable[startIndex];
   if(array1 == -1 && fld.elementCount == 1)
      return dataFieldManager.getData(fld.type, (void *) (DWORD(dat) + fld.offset), 0);
   if(array1 >= 0 && array1 < fld.elementCount)
      return dataFieldManager.getData(fld.type, (void *) (DWORD(dat) + fld.offset), array1);
   return "False";
}


//@WRITTEN 0x005533c4 DynamicDataPlugin::setDataField
void DynamicDataPlugin::setDataField(StringTableEntry objectName, StringTableEntry slotName, const char *array, int argc, const char **argv)
{
   const char *field;
   if(!array)
      field = slotName;
   else
   {
      char buf[512];
      strcpy(buf, slotName);
      strcat(buf, array);
      field = stringTable.insert(buf);
   }

   if(objectName)
   {
      // see if it's a game base
      SimObject *obj = manager->findObject(objectName);
      if(obj)
      {
         obj->setFieldValue(field, argv[0]);
         return;
      }
   }
   DataBlockManager::DataBlockBase *dat = gCampaignDataBlocks.findDefinition(objectName);
   if(!dat)
   {
      Console->printf("Could not locate object: %s", objectName);
      return;
   }
   DynamicDataBlockClass *cls = dat->registeredClass;
   if(!cls)
      return;
   int startIndex = (((DWORD) slotName) >> 2) % cls->fieldTableSize;
   while(cls->fieldTable[startIndex].fieldName != slotName)
   {
      if(!cls->fieldTable[startIndex].fieldName)
      {
         Console->printf("object: \"%s\" does not have a field: \"%s\"", objectName, slotName);
         return;
      }
      startIndex++;
      if(startIndex >= cls->fieldTableSize)
         startIndex = 0;
   }
   dat->definitionActive = 0;
   Persistent::AbstractTaggedClass::Field *fld = &cls->fieldTable[startIndex];
   int array1 = array ? atoi(array) : -1;

   if(array1 == -1 && fld->elementCount == 1)
      dataFieldManager.setData(fld->type, (void *) (DWORD(dat) + fld->offset), 0, argc, argv);
   else if(array1 >= 0 && array1 < fld->elementCount && fld->elementCount > 1)
      dataFieldManager.setData(fld->type, (void *) (DWORD(dat) + fld->offset), array1, argc, argv);
   else if(array1 == -1 && fld->elementCount == argc)
   {
      int i;
      for(i = 0; i < argc;i++)
         dataFieldManager.setData(fld->type, (void *) (DWORD(dat) + fld->offset), i, 1, argv + i);
   }
   else
      Console->printf("setDataField: array set access out of range.");
}


// The address of field `index` inside a data block, re-evaluated at every use as the original arms do.
static inline UInt8 *fieldAddress( DataBlockManager::DataBlockBase *object, DynamicDataBlockClass *recordClass, Int32 index )
{
   return reinterpret_cast<UInt8 *>( object ) + recordClass->fieldTable[index].offset;
}

//@WRITTEN 0x005535d0 DynamicDataPlugin::writeObjectByName
void DynamicDataPlugin::writeObjectByName( FileWStream &stream, const char *name )
{
   DataBlockManager::DataBlockBase *object = gCampaignDataBlocks.findDefinition( name );
   if( !object )
   {
      Console->printf( "Could not locate object: %s", name );
      return;
   }
   DynamicDataBlockClass *recordClass = object->registeredClass;
   if( !recordClass ) return;
   Int32 rank = 0;
   for( ;; )
   {
      Int32 fieldIndex = 0;
      for( ; fieldIndex < recordClass->fieldTableSize; ++fieldIndex )
         if( recordClass->fieldTable[fieldIndex].ranking == rank ) break;
      if( fieldIndex == recordClass->fieldTableSize ) break;
      ++rank;
      switch( recordClass->fieldTable[fieldIndex].type )
      {
         case TypeString:
         case TypeCaseString:
         {
            const char **slot = reinterpret_cast<const char **>( fieldAddress( object, recordClass, fieldIndex ) );
            if( *slot )
            {
               Int32 length = strlen( *slot ) + 1;
               stream.write( 4, &length );   // the length word is a stack temporary, not a register copy
               stream.write( length, *slot );
            }
            else
               stream.write( 4, 0 );        // original passes a NULL buffer for the zero length word
            break;
         }
         case TypeInt: stream.write( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;             // separate blocks: the original jump table has 7 targets
         case TypeFloat: stream.write( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypeBool: stream.write( 1, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypePoint3F: stream.write( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypeColorF: stream.write( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
      }
   }
}

//@WRITTEN 0x0055378c DynamicDataPlugin::readObjectByName
void DynamicDataPlugin::readObjectByName( FileRStream &stream, const char *name )
{
   DataBlockManager::DataBlockBase *object = gCampaignDataBlocks.findDefinition( name );
   if( !object )
   {
      Console->printf( "Could not locate object: %s", name );
      return;
   }
   readObjectFields( stream, object, false );
}

//@WRITTEN 0x005537c8 DynamicDataPlugin::readObjectFields
void DynamicDataPlugin::readObjectFields( StreamIO &stream,
                                          DataBlockManager::DataBlockBase *object,
                                          bool ownStrings )
{
   DynamicDataBlockClass *recordClass = object->registeredClass;
   if( !recordClass ) return;
   object->definitionActive = ownStrings;
   Int32 rank = 0;
   for( ;; )
   {
      Int32 fieldIndex = 0;
      for( ; fieldIndex < recordClass->fieldTableSize; ++fieldIndex )
         if( recordClass->fieldTable[fieldIndex].ranking == rank ) break;
      if( fieldIndex == recordClass->fieldTableSize ) break;
      ++rank;
      switch( recordClass->fieldTable[fieldIndex].type )
      {
         case TypeString:
         case TypeCaseString:
         {
            const char **slot = NULL;
            char *text;
            Int32 length;
            stream.read( &length );
            slot = reinterpret_cast<const char **>( fieldAddress( object, recordClass, fieldIndex ) );
            if( length )
            {
               text = new char[length];
               stream.read( length, text );
               if( ownStrings ) *slot = text;
               else
               {
                  *slot = stringTable.insert( text, false );
                  delete [] text;
               }
            }
            else
            {
               if( ownStrings )
               {
                  text = new char[1];
                  *slot = text;
                  text[0] = 0;
               }
               else *slot = stringTable.insert( "", false );
            }
            break;
         }
         case TypeInt: stream.read( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypeFloat: stream.read( 4, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypeBool: stream.read( 1, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypePoint3F: stream.read( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
         case TypeColorF: stream.read( 12, fieldAddress( object, recordClass, fieldIndex ) ); break;
      }
   }
}

//@WRITTEN 0x005539b0 DynamicDataPlugin::writeClassType
void DynamicDataPlugin::writeClassType( FileWStream &stream, int type )
{
   Vector<DataBlockManager::Entry> &entries = gCampaignDataBlocks.categories[type];
   stream.write( Int32( ssDynamicClassFileVersion ) );
   stream.write( Int32( type ) );
   stream.write( Int32( entries.size() ) );
   for( Int32 i = 0; i < entries.size(); ++i )
   {
      stream.writeString( entries[i].name );
      writeObjectByName( stream, entries[i].name );
   }
}

//@WRITTEN 0x00553a3c DynamicDataPlugin::readClassType
void DynamicDataPlugin::readClassType( FileRStream &stream )
{
   Int32 version;
   stream.read( &version );
   if( version != ssDynamicClassFileVersion )
   {
      Console->printf( "Stopping dynDataReadClassType: file has invalid version" );
      return;
   }
   Int32 category;
   stream.read( &category );
   DynamicDataBlockClass *recordClass;
   for( recordClass = classes; recordClass; recordClass = recordClass->nextClass )
      if( recordClass->dbmClass == category )
         break;
   if( !recordClass )
   {
      Console->printf( "stopping dynDataReadClassType, unknown type" );
      return;
   }
   Int32 count;
   stream.read( &count );
   for( Int32 i = 0; i < count; ++i )
   {
      char nameBuffer[260];
      stream.readString( nameBuffer );
      const char *name = stringTable.insert( nameBuffer, false );
      DataBlockManager::DataBlockBase *object = gCampaignDataBlocks.findDefinition( name );
      if( object && object->categoryId != category )
      {
         console->printf( "stopping dynDataReadClassType: could not load %s, object of different type already exists", name );
         return;
      }
      if( !object ) gCampaignDataBlocks.addDefinition( name, category, recordClass );
      readObjectByName( stream, name );
   }
}

//@WRITTEN 0x00553b74 DynamicDataPlugin::readDetachedClassRecords
bool DynamicDataPlugin::readDetachedClassRecords(
   StreamIO &stream, Vector<DataBlockManager::DataBlockBase *> &records )
{
   Int32 version;
   stream.read( &version );
   if( version != ssDynamicClassFileVersion )
   {
      Console->printf( "Stopping dynDataReadClassType: file has invalid version" );
      return false;
   }

   Int32 category;
   stream.read( &category );
   DynamicDataBlockClass *recordClass;
   for( recordClass = classes; recordClass; recordClass = recordClass->nextClass )
      if( recordClass->dbmClass == category )
         break;
   if( !recordClass )
   {
      Console->printf( "stopping dynDataReadClassType, unknown type" );
      return false;
   }

   Int32 count;
   stream.read( &count );
   for( Int32 i = 0; i < count; ++i )
   {
      char nameBuffer[260];
      stream.readString( nameBuffer );
      DataBlockManager::DataBlockBase *object =
         gCampaignDataBlocks.createByTypeId( category );
      if( !object )
      {
         Console->printf( "stopping dynDataReadClassType: could not create data block type" );
         return false;
      }
      object->registeredClass = recordClass;
      object->categoryId = category;
      readObjectFields( stream, object, true );
      records.push_back( object );
   }
   return true;
}

//----------------------------------------------------------------------------

static char returnBuffer[1024];

//----------------------------------------------------------------------------

static const char *getDataTypeString(void *dptr)
{
   return *((const char **)(dptr));
}

static void setDataTypeString(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      *((const char **) dptr) = stringTable.insert(argv[0], true);
   else
      Console->printf("Cannot set multiple args to a single string.");
}

static void setDataTypeCaseString(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      *((const char **) dptr) = stringTable.insert(argv[0], true);
   else
      Console->printf("Cannot set multiple args to a single string.");
}

//----------------------------------------------------------------------------

static const char *getDataTypeInt(void *dptr)
{
   sprintf(returnBuffer, "%d", *((int *) dptr) );
   return returnBuffer;
}

static void setDataTypeInt(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      *((int *) dptr) = atoi(argv[0]);
   else
      Console->printf("Cannot set multiple args to a single int.");
}

static const char *getDataTypeFloat(void *dptr)
{
   sprintf(returnBuffer, "%g", *((float *) dptr) );
   return returnBuffer;
}

static void setDataTypeFloat(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      *((float *) dptr) = atof(argv[0]);
   else
      Console->printf("Cannot set multiple args to a single float.");
}

static const char *getDataTypeBool(void *dptr)
{
   return *((bool *) dptr) ? "True" : "False";
}

static void setDataTypeBool(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      *((bool *) dptr) = CMDConsole::getBool(argv[0]);
   else
      Console->printf("Cannot set multiple args to a single float.");
}

//----------------------------------------------------------------------------

static const char *getDataTypePoint3F(void *dptr)
{
   Point3F *pt = (Point3F *) dptr;
   sprintf(returnBuffer, "%g %g %g", pt->x, pt->y, pt->z);
   return returnBuffer;
}

static void setDataTypePoint3F(void *dptr, int argc, const char **argv)
{
   if(argc == 1)
      sscanf(argv[0], "%f %f %f", &((Point3F *) dptr)->x, &((Point3F *) dptr)->y, &((Point3F *) dptr)->z);
   else if(argc == 3)
      *((Point3F *) dptr) = Point3F(atof(argv[0]), atof(argv[1]), atof(argv[2]));
   else
      Console->printf("Point3F must be set as { x, y, z } or \"x y z\"");
}

//----------------------------------------------------------------------------

static const char *getDataTypeColorF(void *dptr)
{
   ColorF *pt = (ColorF *) dptr;
   sprintf(returnBuffer, "%g %g %g", pt->red, pt->green, pt->blue);
   return returnBuffer;
}

static void setDataTypeColorF(void *dptr, int argc, const char **argv)
{
   if(argc == 3)
      *((ColorF *) dptr) = ColorF(atof(argv[0]), atof(argv[1]), atof(argv[2]));
   else
      Console->printf("ColorF must be set as { red, green, blue }");
}
