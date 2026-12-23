#include <grdFile.h>
#include <ssSubsystemQueries.h>
#include <ssControlAxisQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ssCampaignSquadState.h>
#include <ssDynamicDataCollections.h>   // stable build
#line 7
#include <ssVehicleSelectIo.h>
#include <ssConnectRequest.h>
#include <ssVehicleClass.h>
#include <ssShellControls.h>
#include <dir.h>

#define SS_CAMPAIGN_SCRIPT_PATH "campaign\\%s\\campaign.cs"
#define SS_TRAINING_CAMPAIGN_SCRIPT_PATH "training\\campaign.cs"
#define SS_CAMPAIGN_DIRECTORY_PATH "campaign\\%s"
#define SS_CAMPAIGN_PATH_BUFFER_CAPACITY 256
#define SS_CAMPAIGN_SCRIPT_EXEC "exec($temp);"
#define SS_CAMPAIGN_INVENTORY_INIT "campaignInitInventories();"


// The original writer emits a length and then calls StreamIO::write even when
// the length is zero. Keep that call for every fixed-format string field.
#define SS_WRITE_SAVED_TEXT(value) do { \
   const char *ssText = (value); \
   Int32 ssLength = ssText && *ssText ? strlen( ssText ) + 1 : 0; \
   stream->write( ssLength ); \
   stream->write( ssLength, ssText ); \
} while(0)

// The roster writer re-reads the member for the test, the length and the write.
#define SS_WRITE_SAVED_MEMBER(value) do { \
   Int32 ssLength = (value) && *(value) ? strlen( value ) + 1 : 0; \
   stream->write( ssLength ); \
   stream->write( ssLength, value ); \
} while(0)

#define SS_WRITE_SAVED_MEMBER_L(value) do { \
   ssLength = (value) && *(value) ? strlen( value ) + 1 : 0; \
   stream->write( ssLength ); \
   stream->write( ssLength, value ); \
} while(0)

Int32 ssCampaignSaveVersion = SS_CAMPAIGN_SAVE_VERSION;

// The startup code constructs both rosters.
SSCampaignRoster gCampaignRoster;
SSCampaignRoster gCampaignScreenRoster;

// writes the campaign date as its digits with a decimal point after the leading ones.  Nothing is
// written (the text stays empty) until a save game is loaded.  A Cybrid player's date is 7 digits with the point after the third, any other
// race's 8 digits with the point after the fourth.
//@WRITTEN 0x00555e8c formatCampaignDate
void formatCampaignDate( Int32 date, char *text )
{
   char digits[ 16 ];

   text[ 0 ] = 0;
   if( gCampaignRoster.saveGameLoaded )
   {
      if( stricmp( gCampaignRoster.player.race, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) ) == 0 )
      {
         sprintf( digits, "%07d", date );
         strncpy( text, digits, 3 );
         text[ 3 ] = 0;
         strcat( text, "." );
         strcat( text, digits + 3 );
      }
      else
      {
         sprintf( digits, "%08d", date );
         strncpy( text, digits, 4 );
         text[ 4 ] = 0;
         strcat( text, "." );
         strcat( text, digits + 4 );
      }
   }
}

//@WRITTEN 0x00555f54 CampaignState::CampaignState
CampaignState::CampaignState()
{
   reset();
}

//@WRITTEN 0x00555f74 CampaignState::~CampaignState
CampaignState::~CampaignState()
{
   clear();
}

// Initialises and resets the campaign progress record; called by the constructor, the destructor
// and clearCampaignRecord.  Every store is a zero except one byte, which is set to 1.
//@WRITTEN 0x00555f98 CampaignState::reset
void CampaignState::reset()
{
   recordId = 0;
   name = 0;
   headMedia = 0;
   race = 0;
   active = 1;
   combatDrops = 0;
   kills = 0;
   personality = 0;
   bioRichText = 0;
   generic = 0;
   isGenericReservoir = 0;
   soundVolName = 0;
   volume = 0;
   age = 0;
   birthDate = 0;
   planetOfBirth = 0;
   assessment = 0;
   occupation = 0;
   affiliation = 0;
   primaryRedactorConcern = 0;
   callsign = 0;
   for (int i = 0; i < SS_PILOT_CHAT_COUNT; i++)
      quickChat[i] = 0;
}

// A function of its own that only calls reset(); the destructor, the saved-game reader and the
// roster clear call it.
//@WRITTEN 0x0055602c CampaignState::clear
void CampaignState::clear()
{
   reset();
}

//@WRITTEN 0x00556034 CampaignState::computeWeightedCombatScore
Int32 CampaignState::computeWeightedCombatScore() const
{
   return 2 * combatDrops + kills;
}

// The pilot's AI factors move with the combat score he has just earned: his skill and accuracy rise and the intervals between his
// actions fall, each within its limit.  The first limit is the greatest the factor may be, the others the least.
#define PILOT_SKILL_STEP 0.02f
#define PILOT_SKILL_MAX 1.0f
#define PILOT_ACCURACY_STEP 0.02f
#define PILOT_ACCURACY_MAX 1.0f
#define PILOT_TRACK_STEP -0.05f
#define PILOT_TRACK_MIN 0.2f
#define PILOT_FIRE_STEP -0.05f
#define PILOT_FIRE_MIN 0.4f
#define PILOT_LOS_STEP -0.05f
#define PILOT_LOS_MIN 0.2f
#define PILOT_ORDER_STEP -0.2f
#define PILOT_ORDER_MIN 2.0f

//@WRITTEN 0x00556044 stepPilotAiFactors
static void stepPilotAiFactors( CampaignState *pilot, Int32 scoreGain )
{
   float skillStep = PILOT_SKILL_STEP;
   float skillMax = PILOT_SKILL_MAX;
   float accuracyStep = PILOT_ACCURACY_STEP;
   float accuracyMax = PILOT_ACCURACY_MAX;
   float trackStep = PILOT_TRACK_STEP;
   float trackMin = PILOT_TRACK_MIN;
   float fireStep = PILOT_FIRE_STEP;
   float fireMin = PILOT_FIRE_MIN;
   float losStep = PILOT_FIRE_STEP;   // original reserves its slot (0x20) but the line-of-sight factor steps by fireStep
   float losMin = PILOT_LOS_MIN;
   float orderStep = PILOT_ORDER_STEP;
   float orderMin = PILOT_ORDER_MIN;
   float skill = scoreGain * skillStep + pilot->aiFactors[ SS_PILOT_AI_skill ];
   pilot->aiFactors[ SS_PILOT_AI_skill ] = min( skillMax, skill );
   float accuracy = scoreGain * accuracyStep + pilot->aiFactors[ SS_PILOT_AI_accuracy ];
   pilot->aiFactors[ SS_PILOT_AI_accuracy ] = min( accuracyMax, accuracy );
   float track = scoreGain * trackStep + pilot->aiFactors[ SS_PILOT_AI_trackFreq ];
   pilot->aiFactors[ SS_PILOT_AI_trackFreq ] = max( trackMin, track );
   float fire = scoreGain * fireStep + pilot->aiFactors[ SS_PILOT_AI_fireFreq ];
   pilot->aiFactors[ SS_PILOT_AI_fireFreq ] = max( fireMin, fire );
   float los = scoreGain * fireStep + pilot->aiFactors[ SS_PILOT_AI_LOSFreq ];
   pilot->aiFactors[ SS_PILOT_AI_LOSFreq ] = max( losMin, los );
   float order = scoreGain * orderStep + pilot->aiFactors[ SS_PILOT_AI_orderFreq ];
   pilot->aiFactors[ SS_PILOT_AI_orderFreq ] = max( orderMin, order );
}

//@WRITTEN 0x005561e8 CampaignState::awardPilotCombatScore
void CampaignState::awardPilotCombatScore()
{
   Int32 score = computeWeightedCombatScore();
   Int32 gain = score - weightedCombatScore;
   if( gain > 0 )
      stepPilotAiFactors( this, gain );
   weightedCombatScore = score;
}

// The rank titles, by weighted combat score: the first one whose limit the score is under, the last for the rest.
// Human pilots read tags 0x20058..0x2005e, the other race's 0x1febe..0x1fec4.
#define SS_RANK_LIMIT_1 5
#define SS_RANK_LIMIT_2 12
#define SS_RANK_LIMIT_3 20
#define SS_RANK_LIMIT_4 45
#define SS_RANK_LIMIT_5 70
#define SS_RANK_LIMIT_6 150

//@WRITTEN 0x00556214 CampaignState::pilotRankLabel
const char *CampaignState::pilotRankLabel()
{
   Int32 score = computeWeightedCombatScore();
   bool human = !stricmp( gCampaignRoster.player.race, SimTagDictionary::getString( IDSTR_RACE_CYBRID ) );
   if( human )
   {
      if( score < SS_RANK_LIMIT_1 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_NOVICE );
      if( score < SS_RANK_LIMIT_2 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_GREEN );
      if( score < SS_RANK_LIMIT_3 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_REGULAR );
      if( score < SS_RANK_LIMIT_4 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_VETERAN );
      if( score < SS_RANK_LIMIT_5 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_ELITE );
      if( score < SS_RANK_LIMIT_6 )
         return SimTagDictionary::getString( IDSTR_REP_CYBRID_SUPER_ELITE );
      return SimTagDictionary::getString( IDSTR_REP_CYBRID_LEGENDARY );
   }
   if( score < SS_RANK_LIMIT_1 )
      return SimTagDictionary::getString( IDSTR_REP_NOVICE );
   if( score < SS_RANK_LIMIT_2 )
      return SimTagDictionary::getString( IDSTR_REP_GREEN );
   if( score < SS_RANK_LIMIT_3 )
      return SimTagDictionary::getString( IDSTR_REP_REGULAR );
   if( score < SS_RANK_LIMIT_4 )
      return SimTagDictionary::getString( IDSTR_REP_VETERAN );
   if( score < SS_RANK_LIMIT_5 )
      return SimTagDictionary::getString( IDSTR_REP_ELITE );
   if( score < SS_RANK_LIMIT_6 )
      return SimTagDictionary::getString( IDSTR_REP_SUPER_ELITE );
   return SimTagDictionary::getString( IDSTR_REP_LEGENDARY );
}

//@WRITTEN 0x0055632c CampaignState::pilotAccuracyLabel
const char *CampaignState::pilotAccuracyLabel()
{
   if( aiFactors[ SS_PILOT_AI_accuracy ] < 0.2 )
      return SimTagDictionary::getString( IDSTR_SKILL_POOR );
   if( aiFactors[ SS_PILOT_AI_accuracy ] < 0.4 )
      return SimTagDictionary::getString( IDSTR_SKILL_FAIR );
   if( aiFactors[ SS_PILOT_AI_accuracy ] < 0.6 )
      return SimTagDictionary::getString( IDSTR_SKILL_AVERAGE );
   if( aiFactors[ SS_PILOT_AI_accuracy ] < 0.8 )
      return SimTagDictionary::getString( IDSTR_SKILL_GOOD );
   if( aiFactors[ SS_PILOT_AI_accuracy ] < 1.0f )
      return SimTagDictionary::getString( IDSTR_SKILL_EXCELLENT );
   return SimTagDictionary::getString( IDSTR_SKILL_ACE );
}

//@WRITTEN 0x005563ec CampaignState::pilotSkillLabel
const char *CampaignState::pilotSkillLabel()
{
   if( aiFactors[ SS_PILOT_AI_skill ] < 0.2 )
      return SimTagDictionary::getString( IDSTR_SKILL_POOR );
   if( aiFactors[ SS_PILOT_AI_skill ] < 0.4 )
      return SimTagDictionary::getString( IDSTR_SKILL_FAIR );
   if( aiFactors[ SS_PILOT_AI_skill ] < 0.6 )
      return SimTagDictionary::getString( IDSTR_SKILL_AVERAGE );
   if( aiFactors[ SS_PILOT_AI_skill ] < 0.8 )
      return SimTagDictionary::getString( IDSTR_SKILL_GOOD );
   if( aiFactors[ SS_PILOT_AI_skill ] < 1.0f )
      return SimTagDictionary::getString( IDSTR_SKILL_EXCELLENT );
   return SimTagDictionary::getString( IDSTR_SKILL_ACE );
}

//@WRITTEN 0x005564ac CampaignState::writeSavedGame
bool CampaignState::writeSavedGame( StreamIO *stream ) const
{
   stream->write( recordId );
   SS_WRITE_SAVED_MEMBER( name );
   SS_WRITE_SAVED_MEMBER( headMedia );
   SS_WRITE_SAVED_MEMBER( race );
   SS_WRITE_SAVED_MEMBER( personality );
   SS_WRITE_SAVED_MEMBER( bioRichText );
   stream->write( combatDrops );
   stream->write( kills );
   stream->write( (UInt8) active );
   stream->write( aiFactors[0] );
   stream->write( aiFactors[1] );
   stream->write( aiFactors[2] );
   stream->write( aiFactors[3] );
   stream->write( aiFactors[4] );
   stream->write( aiFactors[5] );
   stream->write( aiFactors[6] );
   stream->write( aiFactors[7] );
   stream->write( aiFactors[8] );
   stream->write( aiFactors[9] );
   stream->write( (UInt8) generic );
   stream->write( (UInt8) isGenericReservoir );
   SS_WRITE_SAVED_MEMBER( birthDate );
   SS_WRITE_SAVED_MEMBER( age );
   SS_WRITE_SAVED_MEMBER( planetOfBirth );
   SS_WRITE_SAVED_MEMBER( assessment );
   SS_WRITE_SAVED_MEMBER( occupation );
   SS_WRITE_SAVED_MEMBER( affiliation );
   SS_WRITE_SAVED_MEMBER( primaryRedactorConcern );
   SS_WRITE_SAVED_MEMBER( callsign );
   if( soundVolName )
   {
      stream->write( (UInt8) 1 );
      Int32 length = strlen( soundVolName ) + 1;
      stream->write( length );
      stream->write( length, soundVolName );
      for( Int32 i = 0; i < 0x2d; ++i )
      {
         length = strlen( quickChat[i] ) + 1;
         stream->write( length );
         stream->write( length, quickChat[i] );
      }
   }
   else
      stream->write( (UInt8) 0 );
   return stream->getStatus() == STRM_OK;
}

// stable build: one text of a saved game: its length, then the text with its end mark.  A length that is negative or
// larger than the buffer refuses the file (it was read onto the stack untested).  `buf` holds `size` + 1 bytes.
static bool readSavedText( StreamIO *stream, char *buf, Int32 size, Int32 *length )
{
   *length = 0;
   if( !stream->read( length ) || *length < 0 || *length > size ) return false;
   if( *length && !stream->read( *length, buf ) ) return false;
   buf[ *length ] = 0;
   return true;
}

#line 316
//@WRITTEN 0x00556a7c CampaignState::readSavedGame
bool CampaignState::readSavedGame( StreamIO *stream )
{
   clear();
   stream->read( &recordId );
   Int32 length;
   char buf[2048 + 1];
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) name = stringTable.insert( buf, true );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) headMedia = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) race = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) personality = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) bioRichText = stringTable.insert( buf, false );
   stream->read( &combatDrops );
   stream->read( &kills );
   stream->read( &active );
   stream->read( &aiFactors[0] );
   stream->read( &aiFactors[1] );
   stream->read( &aiFactors[2] );
   stream->read( &aiFactors[3] );
   stream->read( &aiFactors[4] );
   stream->read( &aiFactors[5] );
   stream->read( &aiFactors[6] );
   stream->read( &aiFactors[7] );
   stream->read( &aiFactors[8] );
   stream->read( &aiFactors[9] );
   stream->read( &generic );
   stream->read( &isGenericReservoir );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) birthDate = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) age = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) planetOfBirth = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) assessment = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) occupation = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) affiliation = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) primaryRedactorConcern = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) callsign = stringTable.insert( buf, true );
   bool hasSound = false;
   stream->read( &hasSound );
   if( hasSound )
   {
      if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
      if( length ) soundVolName = stringTable.insert( buf, false );
      for( Int32 i = 0; i < 0x2d; ++i )
      {
         if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
         if( length ) quickChat[i] = stringTable.insert( buf, false );
      }
   }
   return stream->getStatus() == STRM_OK;
}

// The campaign roster's copy of one pilot record: every plain field, and (only when the sound volume name is set) the volume and
// the quick-chat lines.  The ten AI factors are copied one by one.
//@WRITTEN 0x00556fb0 CampaignState::copyFrom
void CampaignState::copyFrom( const CampaignState *source )
{
   recordId = source->recordId;
   active = source->active;
   combatDrops = source->combatDrops;
   kills = source->kills;
   personality = source->personality;
   name = source->name;
   headMedia = source->headMedia;
   race = source->race;
   bioRichText = source->bioRichText;
   generic = source->generic;
   isGenericReservoir = source->isGenericReservoir;
   aiFactors[ SS_PILOT_AI_skill ] = source->aiFactors[ SS_PILOT_AI_skill ];
   aiFactors[ SS_PILOT_AI_accuracy ] = source->aiFactors[ SS_PILOT_AI_accuracy ];
   aiFactors[ SS_PILOT_AI_aggressiveness ] = source->aiFactors[ SS_PILOT_AI_aggressiveness ];
   aiFactors[ SS_PILOT_AI_activateDist ] = source->aiFactors[ SS_PILOT_AI_activateDist ];
   aiFactors[ SS_PILOT_AI_deactivateBuff ] = source->aiFactors[ SS_PILOT_AI_deactivateBuff ];
   aiFactors[ SS_PILOT_AI_targetFreq ] = source->aiFactors[ SS_PILOT_AI_targetFreq ];
   aiFactors[ SS_PILOT_AI_trackFreq ] = source->aiFactors[ SS_PILOT_AI_trackFreq ];
   aiFactors[ SS_PILOT_AI_fireFreq ] = source->aiFactors[ SS_PILOT_AI_fireFreq ];
   aiFactors[ SS_PILOT_AI_LOSFreq ] = source->aiFactors[ SS_PILOT_AI_LOSFreq ];
   aiFactors[ SS_PILOT_AI_orderFreq ] = source->aiFactors[ SS_PILOT_AI_orderFreq ];
   if( source->soundVolName )
   {
      soundVolName = source->soundVolName;
      volume = source->volume;
      for( Int32 i = 0; i < SS_PILOT_CHAT_COUNT; i++ )
         quickChat[ i ] = source->quickChat[ i ];
   }
   birthDate = source->birthDate;
   age = source->age;
   planetOfBirth = source->planetOfBirth;
   assessment = source->assessment;
   occupation = source->occupation;
   affiliation = source->affiliation;
   primaryRedactorConcern = source->primaryRedactorConcern;
   callsign = source->callsign;
   weightedCombatScore = source->weightedCombatScore;
}

//@WRITTEN 0x00557108 SaveGame::Inventory::Inventory
SaveGame::Inventory::Inventory()
{
   m_name = 0;
   clearQuotas();
}

//@WRITTEN 0x0055712c SaveGame::Inventory::~Inventory
SaveGame::Inventory::~Inventory()
{
   m_name = 0;
}

//@WRITTEN 0x00557144 SaveGame::Inventory::copyQuotasFrom
SaveGame::Inventory *SaveGame::Inventory::copyQuotasFrom( const SaveGame::Inventory *source )
{
   m_name = source->m_name;
   memcpy( m_weaponQuota, source->m_weaponQuota, sizeof( m_weaponQuota ) );
   memcpy( m_componentQuota, source->m_componentQuota, sizeof( m_componentQuota ) );
   memcpy( m_chassisQuota, source->m_chassisQuota, sizeof( m_chassisQuota ) );
   memcpy( m_quotaFlags, source->m_quotaFlags, sizeof( m_quotaFlags ) );
   return this;
}

//@WRITTEN 0x005571b8 SaveGame::Inventory::clearQuotas
void SaveGame::Inventory::clearQuotas()
{
   m_name = 0;
   memset( m_weaponQuota, 0, sizeof( m_weaponQuota ) );
   memset( m_componentQuota, 0, sizeof( m_componentQuota ) );
   memset( m_chassisQuota, 0, sizeof( m_chassisQuota ) );
   memset( m_quotaFlags, 0, sizeof( m_quotaFlags ) );
}

//@WRITTEN 0x00557214 SaveGame::Inventory::writeSavedGamePayload
bool SaveGame::Inventory::writeSavedGamePayload( StreamIO *stream ) const
{
   stream->write( sizeof( m_weaponQuota ), m_weaponQuota );
   stream->write( sizeof( m_componentQuota ), m_componentQuota );
   stream->write( sizeof( m_chassisQuota ), m_chassisQuota );
   stream->write( sizeof( m_quotaFlags ), m_quotaFlags );
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x00557274 SaveGame::Inventory::readSavedGamePayload
bool SaveGame::Inventory::readSavedGamePayload( StreamIO *stream )
{
   stream->read( sizeof( m_weaponQuota ), m_weaponQuota );
   stream->read( sizeof( m_componentQuota ), m_componentQuota );
   stream->read( sizeof( m_chassisQuota ), m_chassisQuota );
   stream->read( sizeof( m_quotaFlags ), m_quotaFlags );
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x005572d4 SSCampaignData::findPlanetByName
SaveGame::Inventory *SSCampaignData::findPlanetByName( const char *planetName )
{
   StringTableEntry interned = stringTable.insert( planetName, false );
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      if( !stricmp( planets[i].m_name, interned ) )
         return &planets[i];
   return 0;
}

//@WRITTEN 0x00557328 SaveGame::Inventory::setWeaponQuota
void SaveGame::Inventory::setWeaponQuota( Int32 index, Int32 value )
{
   if( index == -1 )
   {
      for( Int32 i = 0; i < 0x100; ++i )
         m_weaponQuota[i] = value;
      return;
   }
   m_weaponQuota[index] = value;
}

//@WRITTEN 0x00557348 SaveGame::Inventory::adjustWeaponQuota
void SaveGame::Inventory::adjustWeaponQuota( Int32 index, Int32 delta )
{
   if( m_weaponQuota[index] == -1 )
      return;
   m_weaponQuota[index] += delta;
   if( m_weaponQuota[index] < 0 )
      m_weaponQuota[index] = 0;
}

//@WRITTEN 0x00557364 SaveGame::Inventory::setComponentQuota
void SaveGame::Inventory::setComponentQuota( Int32 index, Int32 value )
{
   if( index == -1 )
   {
      for( Int32 i = 0; i < 0x400; ++i )
         m_componentQuota[i] = value;
      return;
   }
   m_componentQuota[index] = value;
}

//@WRITTEN 0x00557388 SaveGame::Inventory::adjustComponentQuota
void SaveGame::Inventory::adjustComponentQuota( Int32 index, Int32 delta )
{
   if( m_componentQuota[index] == -1 )
      return;
   m_componentQuota[index] += delta;
   if( m_componentQuota[index] < 0 )
      m_componentQuota[index] = 0;
}

//@WRITTEN 0x005573b0 SaveGame::Inventory::setChassisQuota
void SaveGame::Inventory::setChassisQuota( Int32 index, Int32 value )
{
   if( index == -1 )
   {
      for( Int32 i = 0; i < 0x40; ++i )
         m_chassisQuota[i] = value;
      return;
   }
   m_chassisQuota[index] = value;
}

//@WRITTEN 0x005573d0 SaveGame::Inventory::adjustChassisQuota
void SaveGame::Inventory::adjustChassisQuota( Int32 index, Int32 delta )
{
   if( m_chassisQuota[index] == -1 )
      return;
   m_chassisQuota[index] += delta;
   if( m_chassisQuota[index] < 0 )
      m_chassisQuota[index] = 0;
}

//@WRITTEN 0x005573f8 SaveGame::Inventory::setQuotaFlag
void SaveGame::Inventory::setQuotaFlag( Int32 index, UInt8 value )
{
   if( index == -1 )
   {
      for( Int32 i = 0; i < 0x20; ++i )
         m_quotaFlags[i] = value;
      return;
   }
   m_quotaFlags[index] = value;
}

//@WRITTEN 0x00557418 SSCampaignData::SSCampaignData
SSCampaignData::SSCampaignData()
{
   resetSavedGameFields();
}

//@WRITTEN 0x0055746c SSCampaignData::resetSavedGameFields
void SSCampaignData::resetSavedGameFields()
{
   // The planet names, in planet order.
   static const UInt32 planetNameTags[ SS_CAMPAIGN_PLANET_COUNT ] = {
      IDSTR_PLANET_DESERT, IDSTR_PLANET_EUROPA, IDSTR_PLANET_ICE, IDSTR_PLANET_MARS, IDSTR_PLANET_MERCURY,
      IDSTR_PLANET_MOON, IDSTR_PLANET_PLUTO, IDSTR_PLANET_TEMPERATE, IDSTR_PLANET_TITAN, IDSTR_PLANET_VENUS };
   campaignDirectory = 0;
   name = 0;
   usePlanetInv = 0;
   scanX = 0;
   encyclopedia = 0;
   curMission = 0;
   scrambleNextMission = 0;
   curDate = 0;
   unidentifiedTailWord = 0;
   techLevel = 1;
   playerTeam = 0;
   playerRace = 0;
   cinematicRec = 0;
   cinematicSmk = 0;
   campaignEndSmk = 0;
   isTraining = 0;
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
   {
      planets[i].clearQuotas();
      planets[i].m_name = SimTagDictionary::getString( planetNameTags[i] );
   }
   loadedPlanet = 0;
   inventory.clearQuotas();
   alternateInventory.clearQuotas();
}

//@WRITTEN 0x0055752c SSCampaignData::copyProgressFrom
SSCampaignData *SSCampaignData::copyProgressFrom( const SSCampaignData *source )
{
   campaignDirectory = source->campaignDirectory;
   name = source->name;
   usePlanetInv = source->usePlanetInv;
   scanX = source->scanX;
   encyclopedia = source->encyclopedia;
   curMission = source->curMission;
   cinematicRec = source->cinematicRec;
   cinematicSmk = source->cinematicSmk;
   campaignEndSmk = source->campaignEndSmk;
   scrambleNextMission = source->scrambleNextMission;
   registeredClass = source->registeredClass;
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      planets[i].copyQuotasFrom( &source->planets[i] );
   unidentifiedTailWord = source->unidentifiedTailWord;
   curDate = source->curDate;
   techLevel = source->techLevel;
   isTraining = source->isTraining;
   loadedPlanet = source->loadedPlanet;
   playerTeam = source->playerTeam;
   playerRace = source->playerRace;
   return this;
}

// Finds the planet's record by interned name, compared as a pointer (no stricmp, unlike
// findPlanetByName), and sets its weapon / component quota.  An unknown name does nothing.
//@WRITTEN 0x005575f0 SSCampaignData::setPlanetWeaponQuota
void SSCampaignData::setPlanetWeaponQuota( const char *planetName, Int32 index, Int32 value )
{
   StringTableEntry interned = stringTable.insert( planetName, false );
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      if( interned == planets[i].m_name )
      {
         planets[i].setWeaponQuota( index, value );
         return;
      }
}

//@WRITTEN 0x00557644 SSCampaignData::setPlanetComponentQuota
void SSCampaignData::setPlanetComponentQuota( const char *planetName, Int32 index, Int32 value )
{
   StringTableEntry interned = stringTable.insert( planetName, false );
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      if( interned == planets[i].m_name )
      {
         planets[i].setComponentQuota( index, value );
         return;
      }
}

//@WRITTEN 0x00557698 SSCampaignData::writeSavedGameHeader
bool SSCampaignData::writeSavedGameHeader( StreamIO *stream ) const
{
   Int32 ssLength;
   Int32 i;
   bool ok = true;
   SS_WRITE_SAVED_MEMBER_L( campaignDirectory );
   SS_WRITE_SAVED_MEMBER_L( name );
   SS_WRITE_SAVED_MEMBER_L( scanX );
   SS_WRITE_SAVED_MEMBER_L( encyclopedia );
   SS_WRITE_SAVED_MEMBER_L( curMission );
   stream->write( scrambleNextMission );
   SS_WRITE_SAVED_MEMBER_L( cinematicRec );
   SS_WRITE_SAVED_MEMBER_L( cinematicSmk );
   SS_WRITE_SAVED_MEMBER_L( campaignEndSmk );
   stream->write( usePlanetInv );
   stream->write( (Int32) SS_CAMPAIGN_PLANET_COUNT );
   for( i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      if( !planets[i].writeSavedGamePayload( stream ) ) return false;
   stream->write( curDate );
   stream->write( unidentifiedTailWord );
   stream->write( techLevel );
   SS_WRITE_SAVED_MEMBER_L( playerTeam );
   SS_WRITE_SAVED_MEMBER_L( playerRace );
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x005579f0 SSCampaignData::readSavedGameHeader
bool SSCampaignData::readSavedGameHeader( StreamIO *stream )
{
   resetSavedGameFields();
   Int32 length;
   char buf[0x400 + 1];
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) campaignDirectory = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) name = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) scanX = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) encyclopedia = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) curMission = stringTable.insert( buf, false );
#line 704
   stream->read( &scrambleNextMission );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) cinematicRec = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) cinematicSmk = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) campaignEndSmk = stringTable.insert( buf, false );
#line 714
   stream->read( &usePlanetInv );
   length = 0;
#line 715
   stream->read( &length );
   if( length != SS_CAMPAIGN_PLANET_COUNT ) return false;
   for( Int32 i = 0; i < SS_CAMPAIGN_PLANET_COUNT; ++i )
      if( !planets[i].readSavedGamePayload( stream ) ) return false;
   stream->read( &curDate );
   stream->read( &unidentifiedTailWord );
   stream->read( &techLevel );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) playerTeam = stringTable.insert( buf, false );
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &length ) ) return false;
   if( length ) playerRace = stringTable.insert( buf, false );
#line 728
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x00557dc8 SSCampaignRoster::SSCampaignRoster
SSCampaignRoster::SSCampaignRoster()
   : records(5), otherRecords(5), savedGameNames(5), stringEntries(5)
{
   dirty = 0;
   saveGameLoaded = 0;
   campaign = 0;
   squadLogoPath = 0;
   squadName = 0;
   for( Int32 i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; ++i )
   {
      pilots[i] = 0;
      vehicles[i].data = 0;
      vehicles[i].length = 0;
   }
   pilots[ SS_CAMPAIGN_PLAYER_SLOT ] = &player;
   campaignOwnedByRegistry = 0;
   stringEntries.clear();
   unidentifiedRosterFlag = 0;
}

//@WRITTEN 0x00557e88 SSCampaignRoster::loadCampaignScript
bool SSCampaignRoster::loadCampaignScript( const char *campaignDirectory,
                                           const char *playerName,
                                           const char *headMediaPath,
                                           const char *squadName,
                                           const char *logoPath, bool training )
{
   clear();
   if( this == &gCampaignRoster )
      gSsCampaignNewsStale = true;         // stable build
#line 760
   char pathBuffer[ SS_CAMPAIGN_PATH_BUFFER_CAPACITY ];
   if( training )
      sprintf( pathBuffer, SS_TRAINING_CAMPAIGN_SCRIPT_PATH );
   else
      sprintf( pathBuffer, SS_CAMPAIGN_SCRIPT_PATH, campaignDirectory );

   FileRStream script;
   if( !script.open( pathBuffer ) )
      return false;
   script.close();
   Console->setVariable( "$temp", pathBuffer );
   Console->evaluate( SS_CAMPAIGN_SCRIPT_EXEC, true, 0, 0 );

   Vector<DataBlockManager::Entry> &campaignBlocks =
       gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_CAMPAIGN ];
   const Int32 campaignDefinitionCount = campaignBlocks.size();
   if( campaignDefinitionCount != 1 )
   {
      if( campaignDefinitionCount != 0 )
         Console->printf( "Error: file \"%s\" multiple Campaign definition", pathBuffer );
      else
         Console->printf( "Error: file \"%s\" missing Campaign definition", pathBuffer );
      return false;
   }

   player.name = stringTable.insert( playerName, true );
   player.headMedia = stringTable.insert( headMediaPath, false );
   if( logoPath ) squadLogoPath = stringTable.insert( logoPath, false );
   if( squadName ) this->squadName = stringTable.insert( squadName, true );

   Vector<DataBlockManager::Entry> &pilotBlocks =
       gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_PILOT ];
   for( Int32 i = 0; i < pilotBlocks.size(); ++i )
   {
      CampaignState *pilot = static_cast<CampaignState *>( pilotBlocks[i].object );
      pilot->weightedCombatScore = pilot->computeWeightedCombatScore();
      if( pilot->isGenericReservoir )
         otherRecords.push_back( pilot );
      else
         records.push_back( pilot );
   }
   gCampaignDataBlocks.resetCategory( SS_CAMPAIGN_BLOCK_PILOT );

   campaign = static_cast<SSCampaignData *>( campaignBlocks[0].object );
   campaign->isTraining = training;
   player.race = campaign->playerRace;
   if( training )
      campaign->campaignDirectory = stringTable.insert( "training", false );
   else
   {
      sprintf( pathBuffer, SS_CAMPAIGN_DIRECTORY_PATH, campaignDirectory );
      campaign->campaignDirectory = stringTable.insert( pathBuffer, false );
   }
   saveGameLoaded = 1;
   campaignOwnedByRegistry = 1;
   dirty = 1;
   unidentifiedRosterFlag = 1;
   Console->evaluate( SS_CAMPAIGN_INVENTORY_INIT, true, 0, 0 );
   return true;
}

//@WRITTEN 0x0055815c SSCampaignRoster::clear
void SSCampaignRoster::clear()
{
   Int32 i;
   stringEntries.clear();
   saveGameLoaded = 0;
   for( i = 0; i < records.size(); ++i )
      delete records[i];
   records.setSize(0);
   for( i = 0; i < otherRecords.size(); ++i )
      delete otherRecords[i];
   otherRecords.setSize(0);
   player.clear();
   player.reset();
   for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; ++i )
   {
      delete[] vehicles[i].data;
      vehicles[i].length = 0;
      vehicles[i].data = 0;
      pilots[i] = 0;
   }
   pilots[ SS_CAMPAIGN_PLAYER_SLOT ] = &player;
   if( !campaignOwnedByRegistry )
      delete campaign;
   else
      gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_CAMPAIGN );
   gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_PILOT );
   campaign = 0;
   campaignOwnedByRegistry = 0;
   stashVehicleQuota.clearQuotas();
   squadLogoPath = 0;
   squadName = 0;
   savedGameNames.setSize(0);
   dirty = 0;
   unidentifiedRosterFlag = 0;
}

//@WRITTEN 0x00558304 SSCampaignRoster::printCampaignInfo
void SSCampaignRoster::printCampaignInfo() const
{
   if( !saveGameLoaded )
   {
      Console->printf( "SaveGame::File not yet initialized" );
      return;
   }
   Console->printf( "Save Game Image:" );
   Console->printf( "  Name:         %s", campaign->name );
   Console->printf( "  Dir:          %s", campaign->campaignDirectory );
   Console->printf( "  UsePlanetInv: %s", campaign->usePlanetInv ? "true" : "false" );
   Console->printf( "  ScanX:        %s", campaign->scanX );
   Console->printf( "  Encyclopeida: %s", campaign->encyclopedia );
   Console->printf( "  Next Mission: %s", campaign->curMission );
   Console->printf( "  Squad Name:   %s", squadName ? squadName : "" );
   Console->printf( "  Squad Logo:   %s", squadLogoPath ? squadLogoPath : "" );
   Console->printf( "  Player Name:  %s", player.name );
   Console->printf( "  Player Bio:   %s", player.bioRichText ? player.bioRichText : "" );
}

//@WRITTEN 0x00558494 SSCampaignRoster::reportSavedGameError
void SSCampaignRoster::reportSavedGameError( Int32 tag, const char *argument )
{
   char *message;
   FormatMessageA( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM,
                   0, GetLastError(), 0x400, (LPSTR)&message, 0, 0 );
   char text[512];
   sprintf( text, SimTagDictionary::getString( tag ), argument );
   strcat( text, message );
   Console->setVariable( "Dlg::Error", text );
   LocalFree( message );
}

//@WRITTEN 0x0055850c SSCampaignRoster::saveGame
bool SSCampaignRoster::saveGame( const char *name )
{
   if( !saveGameLoaded ) return false;
   WIN32_FIND_DATAA found;
   HANDLE path = FindFirstFileA( SS_CAMPAIGN_SAVE_DIRECTORY, &found );
   if( path == INVALID_HANDLE_VALUE || !(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) )
   {
      if( _mkdir( SS_CAMPAIGN_SAVE_DIRECTORY ) == -1 )
      {
         reportSavedGameError( IDSTR_CANNOT_CREATE_DIR,
                                      SS_CAMPAIGN_SAVE_DIRECTORY );
         return false;
      }
   }
   else FindClose( path );
   FileWStream file( true );
   char fileName[1024];
   sprintf( fileName, "%s\\%s", SS_CAMPAIGN_SAVE_DIRECTORY, name );
   if( !file.open( fileName ) )
   {
      reportSavedGameError( IDSTR_CANNOT_SAVE_FILE, name );
      return false;
   }
   LZHWStream compressed;
   compressed.attach( file );
   bool written = writeSavedGame( &compressed );
   compressed.detach();
   file.close();
   if( file.getStatus() != STRM_CLOSED )
   {
      reportSavedGameError( IDSTR_CANNOT_SAVE_FILE, name );
      written = false;
   }
   dirty = 0;
   return written;
}

//@WRITTEN 0x00558678 SSCampaignRoster::loadSavedGame
bool SSCampaignRoster::loadSavedGame( const char *name )
{
   clear();
   if( this == &gCampaignRoster )          // stable build; not the preview of the load screen
      gSsCampaignNewsStale = true;
#line 934
   FileRStream file;
   char path[1024];
   sprintf( path, "%s\\%s", SS_CAMPAIGN_SAVE_DIRECTORY, name );
   if( !file.open( path ) ) return false;
   LZHRStream compressed;
   compressed.attach( file );
   bool loaded = readSavedGame( &compressed );
   if( loaded ) saveGameLoaded = 1;
   compressed.detach();
   file.close();
   dirty = 0;
   return loaded;
}

// The vehicle files a campaign can field: every *.fvh the resource volumes hold, then every one in the vehicles directory.  Without
// planet inventories the first file simply becomes the squad vehicle of `slot`.  With them each file is loaded as a depot preview and
// kept only if every part of it is still available (clearUnavailableLoadoutSlots reports no change); the first such vehicle becomes the
// squad vehicle, and one that needed parts removed has the parts it holds counted back (countFilledLoadoutSlots).
//@WRITTEN 0x0055874c SSCampaignRoster::findVehicleResources
void SSCampaignRoster::findVehicleResources( SimManager *manager, Int32 slot )
{
   char *resourcePattern = "*.fvh";
   char *diskPattern = "vehicles\\*.fvh";
   bool noPlanetInventory = !campaign->usePlanetInv;
   if( !noPlanetInventory )
      SimGui::loadCurrentVehicleDef();

   char name[ 256 ];
   FindMatch match( resourcePattern, 256 );
   SimResource::get( manager )->findMatches( &match );
   for( Int32 i = 0; i < match.numMatches(); i++ )
   {
      strcpy( name, match.matchList[ i ] );
      if( noPlanetInventory )
      {
         setSquadVehicleFromFile( manager, slot, name );
         return;
      }
      SimGui::getFileNameFromPath( name );
      if( !SimGui::isVehicleDefAvailable( 0, name, manager, false ) )
      {
         Vehicle *vehicle = loadVehicleDefinition( name, manager );
         vehicle->previewMode = 1;
         vehicle->displayOnly = 1;
         manager->addObject( vehicle );
         if( !SimGui::clearUnavailableLoadoutSlots( vehicle, manager ) )
         {
            setSquadVehicleFromFile( manager, slot, name );
            manager->deleteObject( vehicle );
            return;
         }
         SimGui::countFilledLoadoutSlots( vehicle );
         manager->deleteObject( vehicle );
      }
   }

   WIN32_FIND_DATA data;
   HANDLE find = FindFirstFile( diskPattern, &data );
   if( find != INVALID_HANDLE_VALUE )
   {
      do
      {
         strcpy( name, data.cFileName );
         if( noPlanetInventory )
         {
            setSquadVehicleFromFile( manager, slot, name );
            return;
         }
         SimGui::getFileNameFromPath( name );
         if( !SimGui::isVehicleDefAvailable( 0, name, manager, false ) )
         {
            Vehicle *vehicle = loadVehicleDefinition( name, manager );
            vehicle->previewMode = 1;
            vehicle->displayOnly = 1;
            manager->addObject( vehicle );
            if( !SimGui::clearUnavailableLoadoutSlots( vehicle, manager ) )
            {
               setSquadVehicleFromFile( manager, slot, name );
               manager->deleteObject( vehicle );
               return;
            }
            SimGui::countFilledLoadoutSlots( vehicle );
            manager->deleteObject( vehicle );
         }
      } while( FindNextFile( find, &data ) );
   }
}

//@WRITTEN 0x005589fc SSCampaignRoster::writeSavedGame
bool SSCampaignRoster::writeSavedGame( StreamIO *stream ) const
{
   Int32 i;
   Int32 ssLength;
   stream->write( ssCampaignSaveVersion );
   if( !player.writeSavedGame( stream ) ) return false;
   stream->write( records.size() );
   for( i = 0; i < records.size(); ++i )
      if( !records[i]->writeSavedGame( stream ) ) return false;
   stream->write( otherRecords.size() );
   for( i = 0; i < otherRecords.size(); ++i )
      if( !otherRecords[i]->writeSavedGame( stream ) ) return false;
   if( !campaign->writeSavedGameHeader( stream ) ) return false;
   if( !stashVehicleQuota.writeSavedGamePayload( stream ) ) return false;
   SS_WRITE_SAVED_MEMBER_L( squadLogoPath );
   SS_WRITE_SAVED_MEMBER_L( squadName );
   for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; ++i )
   {
      stream->write( vehicles[i].length );
      if( vehicles[i].length )
         stream->write( vehicles[i].length, vehicles[i].data );
   }
   for( i = 1; i <= 3; ++i )
   {
      Int32 index = -1;
      if( pilots[i] )
      {
         CampaignState *const *entry = records.begin();
         for( ; entry < records.end(); ++entry )
            if( *entry == pilots[i] )
            {
               index = entry - records.begin();
               break;
            }
      }
      stream->write( index );
   }
   stream->write( savedGameNames.size() );
   for( i = 0; i < savedGameNames.size(); ++i )
   {
      const char *first = savedGameNames[i].first;
      const char *second = savedGameNames[i].second;
      SS_WRITE_SAVED_MEMBER_L( first );
      SS_WRITE_SAVED_MEMBER_L( second );
   }
   ssLength = stringEntries.size();
   stream->write( ssLength );
   for( i = 0; i < stringEntries.size(); ++i )
   {
      ssLength = stringEntries[i] && *stringEntries[i] ? strlen( stringEntries[i] ) + 1 : 0;
      stream->write( ssLength );
      if( ssLength ) stream->write( ssLength, stringEntries[i] );
   }
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x00558dc4 SSCampaignRoster::readSavedGame
bool SSCampaignRoster::readSavedGame( StreamIO *stream )
{
   Int32 i;
   Int32 version = 0;
   stream->read( 4, &version );
   if( ssCampaignSaveVersion != version )
   {
      Console->printf( "Cannot read saved game, wrong version" );
      return false;
   }
   if( !player.readSavedGame( stream ) ) return false;

   Int32 count = 0;
   stream->read( 4, &count );
   for( i = 0; i < count; ++i )
   {
      CampaignState *record = new CampaignState;
      if( !record->readSavedGame( stream ) ) return false;
      records.push_back( record );
   }
   stream->read( 4, &count );
   for( i = 0; i < count; ++i )
   {
      CampaignState *record = new CampaignState;
      if( !record->readSavedGame( stream ) ) return false;
      otherRecords.push_back( record );
   }
   campaign = new SSCampaignData;
   if( !campaign->readSavedGameHeader( stream ) ) return false;
   campaignOwnedByRegistry = 0;
   if( !stashVehicleQuota.readSavedGamePayload( stream ) ) return false;

   char buf[ SS_CAMPAIGN_SAVE_STRING_BUFFER_BYTES + 1 ];
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &count ) ) return false;
   if( count )
   {
#line 1117
      squadLogoPath = stringTable.insert( buf, false );
   }
   if( !readSavedText( stream, buf, sizeof( buf ) - 1, &count ) ) return false;
   if( count )
   {
#line 1123
      squadName = stringTable.insert( buf, true );
   }
   for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; ++i )
   {
      vehicles[i].length = 0;
#line 1127
      stream->read( &vehicles[i].length );
      if( vehicles[i].length < 0 || vehicles[i].length > 0x100000 )   // stable build: a vehicle is a few hundred bytes
      {
         vehicles[i].length = 0;
         return false;
      }
#line 1128
      if( vehicles[i].length )
      {
         vehicles[i].data = new UInt8[ vehicles[i].length ];
         if( !stream->read( vehicles[i].length, vehicles[i].data ) ) return false;
      }
   }
   for( i = 1; i <= SS_CAMPAIGN_SQUAD_SLOT_COUNT - 1; ++i )
   {
      Int32 recordIndex = -1;
      stream->read( 4, &recordIndex );
      if( recordIndex >= 0 && records.size() > recordIndex )
         pilots[i] = records[ recordIndex ];
   }

   Int32 nameCount = 0;
   stream->read( 4, &nameCount );
   for( i = 0; i < nameCount; ++i )
   {
      SSCampaignStringPair pair;
      if( !readSavedText( stream, buf, sizeof( buf ) - 1, &count ) ) return false;
      if( count ) pair.first = stringTable.insert( buf, false );
#line 1150
      else pair.first = stringTable.insert( "", false );
      if( !readSavedText( stream, buf, sizeof( buf ) - 1, &count ) ) return false;
      if( count ) pair.second = stringTable.insert( buf, false );
#line 1154
      else pair.second = stringTable.insert( "", false );
      savedGameNames.push_back( pair );
   }
   Int32 entryCount = 0;
   stream->read( 4, &entryCount );
   for( i = 0; i < entryCount; ++i )      // stable build: grows as texts are read, was setSize( count )
   {
      if( !readSavedText( stream, buf, sizeof( buf ) - 1, &count ) ) return false;
      stringEntries.push_back( count ? stringTable.insert( buf, false ) : 0 );
#line 1168
   }
   return stream->getStatus() == STRM_OK;
}

//@WRITTEN 0x0055926c SSCampaignRoster::installLoadedCampaign
bool SSCampaignRoster::installLoadedCampaign()
{
   Vector<DataBlockManager::Entry> &definitions =
      gCampaignDataBlocks.categories[ SS_CAMPAIGN_BLOCK_CAMPAIGN ];
   if( definitions.size() > 1 )
   {
      Console->printf( "Error: multiple Campaign defintions" );
      return false;
   }
   if( definitions.size() == 1 && definitions[0].object == campaign )
   {
      campaignOwnedByRegistry = 1;
      return true;
   }
   gCampaignDataBlocks.clearOwnedCategory( SS_CAMPAIGN_BLOCK_CAMPAIGN );
   Console->evaluate( "Campaign campaignInfo { usePlanetInv = true; };", false, 0, 0 );
   if( definitions.size() != 1 )
   {
      Console->printf( "Error: could not install Campaign defintions" );
      return false;
   }
   campaign->registeredClass =
      static_cast<SSCampaignData *>( definitions[0].object )->registeredClass;
   ::operator delete( definitions[0].object );
   definitions[0].object = campaign;
   campaignOwnedByRegistry = 1;
   return true;
}

//@WRITTEN 0x0055932c SSCampaignRoster::bindPilotSlotByRecordId
void SSCampaignRoster::bindPilotSlotByRecordId( Int32 slot, Int32 recordId )
{
   if( slot < 1 || slot > 3 ) return;
   pilots[slot] = 0;
   for( Int32 i = 0; i < records.size(); ++i )
   {
      if( records[i]->recordId == recordId )
      {
         pilots[slot] = records[i];
         dirty = 1;
         return;
      }
   }
}

//@WRITTEN 0x00559378 SSCampaignRoster::selectSquadMate
void SSCampaignRoster::selectSquadMate( Int32 slot, const char *name )
{
   if( !name ) return;
   const Int32 recordId = findRecordIdByName( name );
   if( recordId != -1 ) bindPilotSlotByRecordId( slot, recordId );
}

//@WRITTEN 0x005593a0 SSCampaignRoster::setSquadVehicleFromFile
void SSCampaignRoster::setSquadVehicleFromFile( SimManager *manager, Int32 slot,
                                                 const char *fileName )
{
   if( slot < 0 || slot > 3 || !fileName ) return;
   vehicles[slot].length = 0;
   delete[] vehicles[slot].data;
   Vehicle *definition = loadVehicleDefinition( fileName, manager );
   if( !definition ) return;
   delete definition;
   FileRStream file;
   char path[256];
   sprintf( path, "vehicles\\%s", fileName );
   if( !file.open( path ) )
   {
      sprintf( path, "training\\%s", fileName );
      if( !file.open( path ) ) return;
   }
   vehicles[slot].length = file.getSize();
   vehicles[slot].data = new UInt8[file.getSize()];
   dirty = 1;
   file.read( file.getSize(), vehicles[slot].data );
   file.close();
}

//@WRITTEN 0x005594e8 SSCampaignRoster::findRecordIdByName
Int32 SSCampaignRoster::findRecordIdByName( const char *name ) const
{
   for( CampaignState *const *p = records.begin(); p < records.end(); p++ )
      if( !stricmp( (*p)->name, name ) ) return (*p)->recordId;
   return -1;
}

// A pointer walk over records; the bound is recomputed on every pass.
//@WRITTEN 0x00559530 SSCampaignRoster::findCampaignEntryByField
CampaignState *SSCampaignRoster::findCampaignEntryByField( Int32 recordId )
{
   for( CampaignState **p = records.begin(); p < records.end(); p++ )
      if( recordId == (*p)->recordId ) return *p;
   return 0;
}

// the index of a record in records, -1 when it is not there.  Nothing in the image calls it.
//@ 0x00559564
Int32 SSCampaignRoster::indexOfRecord( const CampaignState *record ) const
{
   for( Int32 i = 0; i < records.size(); i++ )
      if( records[ i ] == record ) return i;
   return -1;
}

// A deep copy of the roster (applyDefaultServerRules fills the campaign screen's second roster from the live one): the player
// record, both pilot record lists with their records copied, the squad slots re-pointed at the copies, the stored squad vehicles,
// a fresh campaign record (its inventories are not copied), the stash record and the two name lists.
//@WRITTEN 0x00559588 SSCampaignRoster::copyFrom
SSCampaignRoster *SSCampaignRoster::copyFrom( const SSCampaignRoster *source )
{
   Int32 i;
   CampaignState *copy;

   player.copyFrom( &source->player );

   records.setSize( source->records.size() );
   for( i = 0; i < source->records.size(); i++ )
   {
      copy = new CampaignState;
      copy->copyFrom( source->records[ i ] );
      records[ i ] = copy;
   }

   otherRecords.setSize( source->otherRecords.size() );
   for( i = 0; i < source->otherRecords.size(); i++ )
   {
      copy = new CampaignState;
      copy->copyFrom( source->otherRecords[ i ] );
      otherRecords[ i ] = copy;
   }

   pilots[ SS_CAMPAIGN_PLAYER_SLOT ] = &player;
   for( i = 1; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
   {
      pilots[ i ] = 0;
      if( source->pilots[ i ] )
      {
         for( Int32 j = 0; j < source->records.size(); j++ )
         {
            if( source->pilots[ i ] == source->records[ j ] )
            {
               pilots[ i ] = records[ j ];
               break;
            }
         }
      }
   }

   for( i = 0; i < SS_CAMPAIGN_SQUAD_SLOT_COUNT; i++ )
   {
      vehicles[ i ].length = source->vehicles[ i ].length;
      if( vehicles[ i ].length )
      {
         vehicles[ i ].data = new UInt8[ vehicles[ i ].length ];
         memcpy( vehicles[ i ].data, source->vehicles[ i ].data, vehicles[ i ].length );
      }
      else
         vehicles[ i ].data = 0;
   }

   campaign = new SSCampaignData;
   campaign->copyProgressFrom( source->campaign );
   campaignOwnedByRegistry = 0;
   stashVehicleQuota.copyQuotasFrom( &source->stashVehicleQuota );
   squadLogoPath = source->squadLogoPath;
   squadName = source->squadName;
   savedGameNames = source->savedGameNames;
   stringEntries = source->stringEntries;
   dirty = source->dirty;
   saveGameLoaded = 1;
   return this;
}

//@WRITTEN 0x00559828 freeCampaignVehicleSnapshot
void freeCampaignVehicleSnapshot( UInt8 *dirty, Int32 slot )
{
   gCampaignRoster.vehicles[ slot ].length = 0;
   delete[] gCampaignRoster.vehicles[ slot ].data;
   gCampaignRoster.vehicles[ slot ].data = 0;
   *dirty = 1;
}

//@WRITTEN 0x00559854 replaceCampaignVehicleSnapshot
void replaceCampaignVehicleSnapshot( UInt8 *dirty, Int32 slot,
                                       Persistent::Base *vehicle )
{
   *dirty = 1;
   freeCampaignVehicleSnapshot( dirty, slot );
   serializePersistentToMemory( vehicle, &gCampaignRoster.vehicles[ slot ].data,
                                  &gCampaignRoster.vehicles[ slot ].length );
}

// The "$mission::" variables the mission set are copied, by interned name and value, into the roster's list.
//@WRITTEN 0x00559884 SSCampaignRoster::exportMissionVariables
void SSCampaignRoster::exportMissionVariables()
{
   savedGameNames.clear();
   Vector<const char *> names( 5 );
   Vector<const char *> values( 5 );
   Console->exportVariables( "$mission::*", names, values );
   for( Int32 i = 0; i < names.size(); i++ )
   {
      SSCampaignStringPair pair;
      pair.first = stringTable.insert( names[ i ], false );
      pair.second = stringTable.insert( values[ i ], false );
      savedGameNames.push_back( pair );
   }
}

// The campaign's mission variables (name/value pairs the campaign script collected) are set in the console, after the old ones are cleared.
//@WRITTEN 0x00559954 SSCampaignRoster::publishMissionVariables
void SSCampaignRoster::publishMissionVariables()
{
   Console->evaluate( "deleteVariables(\"$mission::*\");" );
   for( Int32 i = 0; i < savedGameNames.size(); i++ )
      Console->setVariable( savedGameNames[ i ].first, savedGameNames[ i ].second );
}

// Adds the mission's title to the roster's list of loading screen lines.
//@WRITTEN 0x0055999c SSCampaignRoster::appendLoadingScreenLine
void SSCampaignRoster::appendLoadingScreenLine( SSMissionBriefInfoBlock *brief )
{
   stringEntries.push_back( brief->title );
}

// The squad's slots 1..3 are closed up: the empty ones go to the end, the pilots and their vehicles keep their order.
//@WRITTEN 0x005599cc SSCampaignRoster::compactSquadSlots
void SSCampaignRoster::compactSquadSlots()
{
   CampaignState *keptPilots[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];
   SSCampaignVehicleSnapshot keptVehicles[ SS_CAMPAIGN_SQUAD_SLOT_COUNT ];
   Int32 count = 1;
   Int32 slot;
   for( slot = 1; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
   {
      if( pilots[ slot ] )
      {
         keptPilots[ count ] = pilots[ slot ];
         keptVehicles[ count ].length = vehicles[ slot ].length;
         keptVehicles[ count ].data = vehicles[ slot ].data;
         count++;
      }
   }
   for( slot = 1; slot < SS_CAMPAIGN_SQUAD_SLOT_COUNT; slot++ )
   {
      if( slot < count )
      {
         pilots[ slot ] = keptPilots[ slot ];
         vehicles[ slot ].length = keptVehicles[ slot ].length;
         vehicles[ slot ].data = keptVehicles[ slot ].data;
      }
      else
      {
         pilots[ slot ] = 0;
         vehicles[ slot ].length = 0;
         vehicles[ slot ].data = 0;
      }
   }
}

// Every generic pilot of the roster list that is not active takes the first active pilot of the other list (the reservoir),
// keeping its own record id; the reservoir pilot is spent.
//@WRITTEN 0x00559a84 SSCampaignRoster::refillGenericPilots
void SSCampaignRoster::refillGenericPilots()
{
   for( Int32 i = 0; i < records.size(); i++ )
   {
      if( records[ i ]->generic && !records[ i ]->active )
      {
         for( Int32 j = 0; j < otherRecords.size(); j++ )
         {
            if( otherRecords[ j ]->active )
            {
               Int32 recordId = records[ i ]->recordId;
               records[ i ]->copyFrom( otherRecords[ j ] );
               otherRecords[ j ]->active = 0;
               records[ i ]->active = 1;
               records[ i ]->generic = 1;
               records[ i ]->isGenericReservoir = 0;
               records[ i ]->recordId = recordId;
               break;
            }
         }
      }
   }
}

// Builds the writeable search path.  Clears the destination, then for every directory entry of
// "campaign\*" whose name does not start with '.', grows the running length (starting at 1 for the
// terminator) by the name plus the ";campaign\" prefix and stops when the limit is not larger;
// otherwise appends ";campaign\" and the name.  The early stop skips FindClose: the handle is leaked.
//@WRITTEN 0x00559b40 buildCampaignDirList
void buildCampaignDirList( char *dest, int limit )
{
   WIN32_FIND_DATAA fd;
   int used = 1;

   *dest = '\0';
   HANDLE h = FindFirstFileA( "campaign\\*", &fd );
   if( h == INVALID_HANDLE_VALUE )
      return;
   do
   {
      if( ( (BYTE) fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) && fd.cFileName[ 0 ] != '.' )
      {
         used = strlen( fd.cFileName ) + used + 10;
         if( used >= limit )
            return;
         strcat( dest, ";campaign\\" );
         strcat( dest, fd.cFileName );
      }
   } while( FindNextFileA( h, &fd ) );
   FindClose( h );
}
