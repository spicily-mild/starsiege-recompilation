#ifndef _SSTEAMRELATION_H_
#define _SSTEAMRELATION_H_

//
// The team hostility matrix and the team colour codes.  See ssTeamRelation.cpp for how
// the matrix's polarity was established -- it is not a free choice, and getting it backwards makes
// friendly fire into the only fire.
//
// Bit b of entry a is set when team a may freely damage team b.  Kept symmetric by
// setTeamHostility, which is the only place that invariant lives.
//

#include <tVector.h>

class BitStream;
struct ColorF;
struct SSComponent;                 // ssLoadout.h: the common head of a component registry entry

#define SS_NUM_HOSTILITY_TEAMS 4

enum SSTeamIndex { TeamYellow = 0, TeamBlue = 1, TeamRed = 2, TeamPurple = 3 };
enum SSTeamMask { TeamMaskYellow = 1, TeamMaskBlue = 2, TeamMaskRed = 4, TeamMaskPurple = 8 };
enum SSTeamColourCode { TeamColourYellow = 0xf0, TeamColourBlue = 0xf1, TeamColourRed = 0xf2, TeamColourPurple = 0xf3 };

// The original neighbourhood.  The registry is the component entry registry, a
// Vector of heap-allocated entries (count, size, block, array pointer;
// its static constructor stub (block size 5) is the end of
// the module that owns it: ssMountableTypes.cpp), and the hostility table follows it with
// nothing between: a plain array of the next module (ssTeamRelation.cpp), with no constructor.  bitMaskToIndex
// answers -1 for a mask that is not 1/2/4/8 and the original callers index table[-1], which reads (and the
// set/clear routines write) byte 3 of the registry's array pointer, because the two sit back to back.
// ssComponentDefs.cpp owns every write to the registry.
extern VectorPtr<SSComponent *> g_ssComponentEntries;
extern UInt8 g_ssTeamHostility[ SS_NUM_HOSTILITY_TEAMS ];
extern UInt8 g_ssTeamHostilityDirty;

Int32 bitMaskToIndex(UInt8 teamMask);

// The original copies are inline predicates, including campaign kill attribution.
inline bool teamsHostile(UInt8 aMask, UInt8 bMask)
{
   if(!aMask || !bMask)
      return false;
   return (g_ssTeamHostility[bitMaskToIndex(aMask)] & bMask) != 0;
}

inline bool teamsFriendly(UInt8 aMask, UInt8 bMask)
{
   if(!aMask || !bMask)
      return false;
   return (g_ssTeamHostility[bitMaskToIndex(aMask)] & bMask) == 0;
}

void resetTeamHostilityStandard( void );
void resetTeamHostilityFreeForAll( void );
void clearTeamHostility( UInt8 teamMask );
void setTeamHostility( UInt8 aMask, UInt8 bMask, bool on );

void packTeamHostility( BitStream *stream );
void unpackTeamHostility( BitStream *stream );

// every arm of the original function loads the whole result register, so the result is a full int, not a UInt8.
class SimManager;
Int32 tagStringToMask( const char *text, SimManager *manager );
const char *maskToTagString( UInt8 mask, SimManager *manager );

UInt8 teamColourCode( Int32 teamIndex );
UInt8 teamColourCodeFromMask( UInt8 teamMask );
UInt8 teamMaskFromColourCode( UInt8 code );
ColorF teamColour( Int32 teamIndex );

#endif
