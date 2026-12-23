//
// ssTeamRelation.cpp -- the team hostility matrix and the team colour codes, recovered from
// Starsiege.exe.  A self-contained cluster of ten small functions around:
//
//    bitMaskToIndex   (in ssTeamBalance.cpp)
//    teamMaskToColorIndex   -> teamColourCodeFromMask
//    teamMaskForIndex   -> teamColourCode
//    mapTeamCodeToIndex   -> teamMaskFromColourCode
//    teamColourForIndex   -> teamColour
//    resetTeamMaskTableToSelfExcluded   -> resetTeamHostilityStandard
//    resetTeamMaskTableToAllRelated   -> resetTeamHostilityFreeForAll
//    clearTeamMaskRelations   -> clearTeamHostility
//    setTeamMaskRelation   -> setTeamHostility
//    packTeamMaskTable   -> packTeamHostility
//    unpackTeamMaskTable   -> unpackTeamHostility
//
// THE table.  The table is four bytes, one per team, each holding a four-bit mask.  It is read
// by at least 24 functions -- area damage, sensors, scoping, target selection, HUD tags -- so
// getting its polarity right matters more than any single one of them.
//
// Polarity.  Two independent arguments fix which way round the relations run, and they agree:
//
//   1. The resets only make sense one way.  resetTeamMaskTableToSelfExcluded sets
//      t[i] = ~(1 << i) & 0x0f -- every team except your own.  If the bit meant "allied" that would
//      mean you are allied with everyone but yourself, which is nonsense.  If it means "hostile" it
//      is exactly a standard team game.  Its sibling sets every entry to 0x0f, hostile to everyone
//      Including your own team, which is a free-for-all.  Two named resets, both sensible, only
//      under the hostile reading.
//
//   2. The damage path agrees.  applyAreaDamageAndImpulse inlines the predicate and
//      branches on it:
//
//        related  -> full damage, untouched
//        NOT related ->
//              single player  (gSaveGameLoaded):  damage *= 0.1
//              multiplayer, unless $server::TeamDamage is set:
//                                                damage *= 0.01
//
//      So the false case is the one that gets scaled down, and the console variable that overrides
//      it is literally named $server::TeamDamage.  "Not related" means friendly.
//
// Hence the mask is named hostility here: bit b of entry a is set when team a may freely damage
// team b.  The relationship is kept symmetric by setTeamMaskRelation, which writes both directions.
//
#include <grdFile.h>             // only for its default-argument literals ".dtb", ".dtf": the string pool starts with them
#include <simAction.h>
#include <string.h>
#include <stdio.h>
#include <console.h>
#include <inspect.h>

#include <simBase.h>
#include <bitstream.h>
#include <ssTeamBalance.h>
#include <ssTeamRelation.h>
#include <simTagDictionary.h>
#include <ssTags.h>

//---------------------------------------------------------------------------------------------
// Four teams, four bits each.
UInt8 g_ssTeamHostility[ SS_NUM_HOSTILITY_TEAMS ];

// Set to 1 by every mutator below and by nothing here that reads it.  It is a
// dirty flag consumed elsewhere; NOT named beyond that, because no consumer has been read.  Both
// mutators set it unconditionally, even when the write changes nothing.
UInt8 g_ssTeamHostilityDirty = 0;


//---------------------------------------------------------------------------------------------
// maskToTagString -- original, 23 instructions.  A team mask to its display string by
// way of its bit index; the middle pair of tags is transposed against the bit order (index 1 ->
// 0x1fc48, index 2 -> 0x1fc47), as tagStringToMask below agrees.  The manager argument (a register) is
// not read.
//@WRITTEN 0x0041a620 maskToTagString
const char *maskToTagString( UInt8 mask, SimManager * )
{
   switch( bitMaskToIndex( mask ) )
   {
      case TeamYellow:
         return SimTagDictionary::getString( IDSTR_TEAM_YELLOW );
      case TeamBlue:
         return SimTagDictionary::getString( IDSTR_TEAM_BLUE );
      case TeamRed:
         return SimTagDictionary::getString( IDSTR_TEAM_RED );
      case TeamPurple:
         return SimTagDictionary::getString( IDSTR_TEAM_PURPLE );
   }
   return 0;
}

//---------------------------------------------------------------------------------------------
// tagStringToMask -- original, 68 instructions.  The inverse: a NULL or empty string,
// no match, or tag 0x1fd63's string all give 0.  The manager argument is not read.
//@WRITTEN 0x0041a664 tagStringToMask
Int32 tagStringToMask( const char *text, SimManager * )
{
   if( !text || !*text )
      return 0;
   if( !stricmp( text, SimTagDictionary::getString( IDSTR_TEAM_YELLOW ) ) )
      return TeamMaskYellow;
   if( !stricmp( text, SimTagDictionary::getString( IDSTR_TEAM_BLUE ) ) )
      return TeamMaskBlue;
   if( !stricmp( text, SimTagDictionary::getString( IDSTR_TEAM_RED ) ) )
      return TeamMaskRed;
   if( !stricmp( text, SimTagDictionary::getString( IDSTR_TEAM_PURPLE ) ) )
      return TeamMaskPurple;
   if( !stricmp( text, SimTagDictionary::getString( IDSTR_TEAM_NEUTRAL ) ) )
      return 0;
   return 0;
}

//---------------------------------------------------------------------------------------------
// bitMaskToIndex.  A chain of decrements rather than a loop or a table:
//
//     mask 1 -> 0      (mask 1)
//     mask 2 -> 1      (mask 2)
//     mask 4 -> 2      (mask 4)
//     mask 8 -> 3      (mask 8)
//     otherwise -> the fall-through
//
// It maps a single-bit team mask to its bit index, and ANY other value -- zero, or a mask with more
// than one bit set -- takes the fall-through rather than being rejected.  Reproduced with the same
// tolerance: a caller passing a multi-bit mask gets the fall-through, not an assertion.
//
// Transcribed but not used by the function below, for the reason set out under "REPRESENTATION
// DIVERGENCE".  It is here because it is a genuine recovered routine that other original code calls
// on genuinely mask-shaped values, and because deleting it would lose the reading.
//
//@WRITTEN 0x0041a714 bitMaskToIndex
Int32 bitMaskToIndex( UInt8 mask )
{
   switch( mask )
   {
      case TeamMaskYellow:  return TeamYellow;
      case TeamMaskBlue:  return TeamBlue;
      case TeamMaskRed:  return TeamRed;
      case TeamMaskPurple:  return TeamPurple;
      default: return -1;
   }
}

// The same codes, reached from a mask instead of an index.
//@WRITTEN 0x0041a740 teamColourCodeFromMask
UInt8 teamColourCodeFromMask( UInt8 teamMask )
{
   switch( teamMask )
   {
      case TeamMaskYellow:  return TeamColourYellow;
      case TeamMaskBlue:  return TeamColourBlue;
      case TeamMaskRed:  return TeamColourRed;
      case TeamMaskPurple:  return TeamColourPurple;
      default: return 0xf9;
   }
}

//---------------------------------------------------------------------------------------------
// The colour codes: 0xF0..0xF3 per team, 0xF9 for anything else.
//
// Two ghidra names in this cluster point the wrong way, and both would produce working-looking code
// that is off by a representation:
//
//   * "teamMaskForIndex" does NOT return a mask.  It returns 0xF0 + index, a colour
//     code, with 0xF9 as the fallback.  Named teamColourCode here.
//   * "mapTeamCodeToIndex" does NOT return an index.  It returns a MASK -- 1, 2, 4, 8
//     for codes 0xF0..0xF3 -- and 0 for anything else.  Named teamMaskFromColourCode.
//
// The 0xF0..0xF3/0xF9 values are single bytes in the 0xF0 range, which is what an inline escape in
// a text string looks like; the pairing with teamColour below is why they are called colour codes.
//
UInt8 teamColourCode( Int32 teamIndex )
{
   switch( teamIndex )
   {
      case TeamYellow:  return TeamColourYellow;
      case TeamBlue:  return TeamColourBlue;
      case TeamRed:  return TeamColourRed;
      case TeamPurple:  return TeamColourPurple;
      default: return 0xf9;
   }
}

// Code back to a mask.  Note the fallback here is 0, NOT 0xF9's team: an unrecognised
// code yields "no team", which teamsHostile then rejects at its zero guard.
//@WRITTEN 0x0041a784 teamMaskFromColourCode
UInt8 teamMaskFromColourCode( UInt8 code )
{
   switch( code )
   {
      case TeamColourYellow: return TeamMaskYellow;
      case TeamColourBlue: return TeamMaskBlue;
      case TeamColourRed: return TeamMaskRed;
      case TeamColourPurple: return TeamMaskPurple;
      default:   return 0;
   }
}

//---------------------------------------------------------------------------------------------
// The actual colours, written through a ColorF the caller owns and returned.
//
//     0 -> 1,1,0   yellow
//     1 -> 0,0,1   blue
//     2 -> 1,0,0   red
//     3 -> 1,0,1   magenta
//     - -> 0,1,1   cyan
//
// The default is a real colour, not black and not an error: an object on no known team still draws.
// There is no null guard on `out`: the original routine stores through it unconditionally.
//
ColorF teamColour( Int32 teamIndex )
{
   switch( teamIndex )
   {
      case TeamYellow:  return ColorF( 1.0f, 1.0f, 0.0f );
      case TeamBlue:  return ColorF( 0.0f, 0.0f, 1.0f );
      case TeamRed:  return ColorF( 1.0f, 0.0f, 0.0f );
      case TeamPurple:  return ColorF( 1.0f, 0.0f, 1.0f );
      default: return ColorF( 0.0f, 1.0f, 1.0f );
   }
}

//---------------------------------------------------------------------------------------------
// The predicate, inlined at every call site rather than existing as a function.  Transcribed from
// which is the clearest of the copies:
//
//     if (!aMask || !bMask) return false;
//     return (table[bitMaskToIndex(aMask)] & bMask) != 0;
//
// The zero guard is the original one.  Any other non-single-bit mask indexes -1 as in the original (S3).
//
//---------------------------------------------------------------------------------------------
// Standard teams: every team hostile to all others, friendly to itself.
void resetTeamHostilityStandard( void )
{
   for( int i = 0; i < SS_NUM_HOSTILITY_TEAMS; i++ )
      g_ssTeamHostility[i] = (UInt8) ( ~( 1 << i ) & 0x0f );
}

//---------------------------------------------------------------------------------------------
// free-for-all: hostile to everyone, own team included.
void resetTeamHostilityFreeForAll( void )
{
   for( int i = 0; i < SS_NUM_HOSTILITY_TEAMS; i++ )
      g_ssTeamHostility[i] = 0x0f;
}

//---------------------------------------------------------------------------------------------
// Remove a team from the matrix entirely, in both directions.
//
//     dirty = 1;
//     table[bitMaskToIndex(mask)] = 0;              ; its own row
//     for (i = 0; i < 4; i++) table[i] &= ~mask & 0x0f;   ; its column
//
// Note the row clear happens before the column pass, and the column pass also touches the row that
// was just cleared -- harmlessly, since 0 & anything is 0.  Kept in that order anyway; reordering
// would be a change with no reason behind it.
//
void clearTeamHostility( UInt8 teamMask )
{
   g_ssTeamHostilityDirty = 1;

   g_ssTeamHostility[ bitMaskToIndex( teamMask ) ] = 0;

   for( int i = 0; i < SS_NUM_HOSTILITY_TEAMS; i++ )
      g_ssTeamHostility[i] &= (UInt8) ( ~teamMask & 0x0f );
}

//---------------------------------------------------------------------------------------------
// Set or clear hostility between two teams, symmetrically.
//
//     dirty = 1;
//     if (on) { table[idx(a)] |= b;  table[idx(b)] |= a; }
//     else    { table[idx(a)] &= ~b; table[idx(b)] &= ~a; }
//
// Writing only one direction would leave a matrix where a shoots b but b cannot shoot back, and
// nothing in the damage path would flag it -- each side asks its own row.  The symmetry is the
// whole invariant of this table, and it lives only here.
//
void setTeamHostility( UInt8 aMask, UInt8 bMask, bool on )
{
   g_ssTeamHostilityDirty = 1;

   if( on )
   {
      g_ssTeamHostility[ bitMaskToIndex( aMask ) ] |= bMask;
      g_ssTeamHostility[ bitMaskToIndex( bMask ) ] |= aMask;
   }
   else
   {
      g_ssTeamHostility[ bitMaskToIndex( aMask ) ] &= (UInt8) ~bMask;
      g_ssTeamHostility[ bitMaskToIndex( bMask ) ] &= (UInt8) ~aMask;
   }
}

//---------------------------------------------------------------------------------------------
// The matrix on the wire: four entries, FOUR BITS each, in order.
//
// Sixteen bits total.  Widening either side to a byte would desynchronise every packet that follows
// it in the same stream, which is the kind of break that shows up far from its cause -- so the bit
// count is spelled out rather than left to a sizeof.
//
void packTeamHostility( BitStream *stream )
{
   for( int i = 0; i < SS_NUM_HOSTILITY_TEAMS; i++ )
      stream->writeInt( g_ssTeamHostility[i], 4 );
}

void unpackTeamHostility( BitStream *stream )
{
   for( int i = 0; i < SS_NUM_HOSTILITY_TEAMS; i++ )
      g_ssTeamHostility[i] = (UInt8) stream->readInt( 4 );
}

// writeFieldTemplateBlock: the five team choices (the 40-byte table,
// copied to the frame) as a SimTagValPair list under tag 0x61ab9 with the current value selected.
//@WRITTEN 0x0041a934 Inspect::writeFieldTemplateBlock
void Inspect::writeFieldTemplateBlock( Int32 team )
{
   // An initialised local aggregate: Borland copies its hidden image with `rep movsd`.
   Inspect::SimTagValPair choices[ 5 ] =
   {
      { IDSTR_TEAM_NEUTRAL, 0 }, { IDSTR_TEAM_YELLOW, 1 }, { IDSTR_TEAM_BLUE, 2 }, { IDSTR_TEAM_RED, 4 }, { IDSTR_TEAM_PURPLE, 8 },
   };
   write( IDITG_TEAM, team, 5, choices );
}

// readFieldTemplateHeader: the team list's header (tag 0x61ab9) read with no list
// buffer -- curPos += 0x30 skips the five pairs -- and the value's low nibble answered.
//@WRITTEN 0x0041a998 Inspect::readFieldTemplateHeader
Int32 Inspect::readFieldTemplateHeader()
{
   Int32 team;
   read( IDITG_TEAM, team, 5, (Inspect::SimTagValPair *) 0 );
   return team & 0xf;
}

//---------------------------------------------------------------------------------------------
// buildMaskCombinationTable -- original, 72 instructions.  One console line per team:
// "<team>: " and the name of every team it is hostile to, each followed by a space.  The line is
// printf'd as its own format.  The manager argument is not read.
//@WRITTEN 0x0041a9cc buildMaskCombinationTable
void buildMaskCombinationTable( SimManager * )
{
   char buf[ 256 ];
   for( int i = 0; i < 4; i++ )
   {
      sprintf( buf, "%s: ", maskToTagString( (UInt8)( 1 << i ), 0 ) );
      for( int j = 0; j < 4; j++ )
      {
         if( teamsHostile( (UInt8)( 1 << i ), (UInt8)( 1 << j ) ) )
         {
            strcat( buf, maskToTagString( (UInt8)( 1 << j ), 0 ) );
            strcat( buf, " " );
         }
      }
      Console->printf( "%s", buf );
   }
}
