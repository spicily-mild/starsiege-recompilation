//----------------------------------------------------------------------------
// CampaignState -- the 0x13c-byte campaign progress record that Starsiege embeds of its
// campaign record (initCampaignRecord builds it by calling a Vector constructor,
// and the next member, a Vector, starts where this one ends).
//
// The saved-game reader establishes the interned string, flag and number widths below.
// Names remain offset based where its field meaning is still unknown. Constructor, reset and
// destructor are implemented.
//
// NOT SimGui::PlayDelegate::reset.  The pair table paired it with the Tribes playDelegate::reset
// as a "similar" BSIM match; the callers (initCampaignState, destroyCampaignRecord,
// clearCampaignRecord) and the 0x13c object size say it belongs to the campaign save/load code.
//----------------------------------------------------------------------------
#ifndef _SSCAMPAIGNSTATE_H_
#define _SSCAMPAIGNSTATE_H_

#include <types.h>
#include <ssCampaignScriptBlocks.h>
#include <ssTags.h>

class SimVolume;

enum
{
   SS_PILOT_CHAT_CR1 = 0,
   SS_PILOT_CHAT_CR2 = 1,
   SS_PILOT_CHAT_GN1 = 2,
   SS_PILOT_CHAT_GN2 = 3,
   SS_PILOT_CHAT_GN3 = 4,
   SS_PILOT_CHAT_GN4 = 5,
   SS_PILOT_CHAT_AT1 = 6,
   SS_PILOT_CHAT_AT2 = 7,
   SS_PILOT_CHAT_GD1 = 8,
   SS_PILOT_CHAT_GD2 = 9,
   SS_PILOT_CHAT_FM1 = 10,
   SS_PILOT_CHAT_FM2 = 11,
   SS_PILOT_CHAT_RE1 = 12,
   SS_PILOT_CHAT_RE2 = 13,
   SS_PILOT_CHAT_GO1 = 14,
   SS_PILOT_CHAT_GO2 = 15,
   SS_PILOT_CHAT_AW1 = 16,
   SS_PILOT_CHAT_HF1 = 17,
   SS_PILOT_CHAT_FW1 = 18,
   SS_PILOT_CHAT_FW2 = 19,
   SS_PILOT_CHAT_SD1 = 20,
   SS_PILOT_CHAT_SU1 = 21,
   SS_PILOT_CHAT_CC1 = 22,
   SS_PILOT_CHAT_CC2 = 23,
   SS_PILOT_CHAT_CC3 = 24,
   SS_PILOT_CHAT_CC4 = 25,
   SS_PILOT_CHAT_VB1 = 26,
   SS_PILOT_CHAT_VB2 = 27,
   SS_PILOT_CHAT_VD1 = 28,
   SS_PILOT_CHAT_VD2 = 29,
   SS_PILOT_CHAT_HT1 = 30,
   SS_PILOT_CHAT_TS1 = 31,
   SS_PILOT_CHAT_TD1 = 32,
   SS_PILOT_CHAT_TD2 = 33,
   SS_PILOT_CHAT_FU1 = 34,
   SS_PILOT_CHAT_FU2 = 35,
   SS_PILOT_CHAT_WT1 = 36,
   SS_PILOT_CHAT_GC1 = 37,
   SS_PILOT_CHAT_GC2 = 38,
   SS_PILOT_CHAT_GC3 = 39,
   SS_PILOT_CHAT_GC4 = 40,
   SS_PILOT_CHAT_AM1 = 41,
   SS_PILOT_CHAT_AM2 = 42,
   SS_PILOT_CHAT_VI1 = 43,
   SS_PILOT_CHAT_DC1 = 44,
   SS_PILOT_CHAT_COUNT = 45
};

enum
{
   SS_PILOT_AI_skill = 0,
   SS_PILOT_AI_accuracy = 1,
   SS_PILOT_AI_aggressiveness = 2,
   SS_PILOT_AI_activateDist = 3,
   SS_PILOT_AI_deactivateBuff = 4,
   SS_PILOT_AI_targetFreq = 5,
   SS_PILOT_AI_trackFreq = 6,
   SS_PILOT_AI_fireFreq = 7,
   SS_PILOT_AI_LOSFreq = 8,
   SS_PILOT_AI_orderFreq = 9,
   SS_PILOT_AI_COUNT = 10
};

class CampaignState : public DataBlockManager::DataBlockBase
{
public:
   Int32 recordId;             // squad record identity, code-derived
   bool  active;               // counted by original squad readers
   Int32 combatDrops;
   Int32 kills;
   const char *personality;         // interned by saved-game reader
   const char *name;           // original roster readers
   const char *headMedia;       // loadCampaignScript
   const char *race;       // loadCampaignScript
   const char *bioRichText;     // CampaignEcho prints Player Bio
   bool  generic;
   bool  isGenericReservoir;
   const char *soundVolName;         // conditional saved-game string
   SimVolume *volume;          // written by loadVehicleAiAndAmbient: the mounted sound volume
   const char *quickChat[SS_PILOT_CHAT_COUNT];   // conditional saved-game strings
   float aiFactors[SS_PILOT_AI_COUNT]; // ten TypeFloat fields
   const char *birthDate;
   const char *age;
   const char *planetOfBirth;
   const char *assessment;
   const char *occupation;
   const char *affiliation;
   const char *primaryRedactorConcern;
   const char *callsign;
   Int32 weightedCombatScore; // loader; not touched by reset

   CampaignState();
   ~CampaignState();
   void reset();
   void clear();               // reset behind its own call, what the dtor, readSavedGame and the roster clear call
   void copyFrom( const CampaignState *source ); // the fields the roster copy carries (not the interned-string owner state)
   Int32 computeWeightedCombatScore() const;   // two points per combat drop, one per kill
   bool readSavedGame( class StreamIO *stream );
   bool writeSavedGame( class StreamIO *stream ) const;
   const char * pilotRankLabel();
   const char * pilotSkillLabel();
   const char * pilotAccuracyLabel();
   void awardPilotCombatScore();
};


// The pilot's rank title for his weighted combat score, from the Human or the other rank list by the campaign's player race.

// The word for the pilot's skill (aiFactors[ SS_PILOT_AI_skill ]) and accuracy (aiFactors[
// SS_PILOT_AI_accuracy ]) rating, in
// fifths of 0..1: tags 0x1fec8..0x1fecd.

#endif
