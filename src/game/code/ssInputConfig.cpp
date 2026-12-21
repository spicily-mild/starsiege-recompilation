//----------------------------------------------------------------------------
// Input configuration console commands.
//
// InputConfig::Plugin, the class behind the five commands of registerInputConfigCommands.
//
// What is reproduced from the original behaviour:
//   * the single id-dispatched callback, the plugin class and
//     its registration in EarthSiegeGame::init
//   * the arities -- each command prints its usage string on any other argument count
//   * the validation -- action tags must parse non-zero, booleans must be "true"/"false" case-insensitively, the axial range
//     type must be "linear", "squared" or "cubed", and a failure abandons the command rather than substituting a default
//   * the ordering rule -- icActionAllowed requires a preceding icNewActionMapType
//   * create-once map types -- a duplicate name is reported and abandoned, NOT replaced
//   * the default-binding registry: icDefaultButtonAction / icDefaultAxialAction file their entries through
//     appendButtonEntry / appendAxialEntry into the map type keyed by the action tag
//   * the diagnostics, which in the original game are how a bad input script is noticed at all
//
// The action-map type object is 36 bytes, and its first 4 are the KEY (the two tVector sub-objects follow it;
// the key is written and the finder reads it back from the same place).
//----------------------------------------------------------------------------

#include <grdFile.h>
#include <simAction.h>
#include "simBase.h"
#include "console.h"
#include "stringTable.h"
#include "simTagDictionary.h"
#include <ssInputConfig.h>
#include <stdlib.h>
#include <string.h>

//----------------------------------------------------------------------------
// InputConfig::Plugin -- the original class behind the five input-config console commands.
//
// ONE callback switching on the command id, exactly as in the original.  Arms: 0 icDefaultButtonAction,
// 1 icDefaultAxialAction, 2 icEchoDefaultActionTable, 3 icNewActionMapType, 4 icActionAllowed (jump table).
// Every arity, argument type, validation rule and message is the original one: a wrong argument
// count prints the usage string to the console the callback was handed, a bad value abandons the command, and
// every failure path returns "false".  Arms 0 and 1 file their entry through appendButtonEntry /
// appendAxialEntry into the record findOrCreateMapType keys by action tag.
//
// The two float parameters of icDefaultButtonAction are the usage string's <make value> and <break value>.
//----------------------------------------------------------------------------

namespace InputConfig
{

//@WRITTEN 0x0040dbec InputConfig::Plugin::Plugin
Plugin::Plugin()
{
   currentAction = 0;
}

// Frees every record both registries own, then clears both.
//@WRITTEN 0x0040dc08 InputConfig::Plugin::~Plugin
Plugin::~Plugin()
{
   Int32 i;

   for( i = 0; i < gSSIcMapTypes.size(); i++ )
      delete gSSIcMapTypes[ i ];
   gSSIcMapTypes.setSize( 0 );

   for( i = 0; i < gSSIcActions.size(); i++ )
      delete gSSIcActions[ i ];
   gSSIcActions.setSize( 0 );
}

// The plugin's own empty startFrame and endFrame.
//@ 0x0040dce4
void Plugin::startFrame()
{
}

//@ 0x0040dce8
void Plugin::endFrame()
{
}

// Print the class name on the console, then register the five commands with ids 0..4 and the
// plugin itself as the callback.
//@WRITTEN 0x0040dcec InputConfig::Plugin::init
void Plugin::init()
{
   console->printf( "Plugin" );
   console->addCommand( DefaultButtonAction,     "icDefaultButtonAction",    this, 0 );
   console->addCommand( DefaultAxialAction,      "icDefaultAxialAction",     this, 0 );
   console->addCommand( EchoDefaultActionTable,  "icEchoDefaultActionTable", this, 0 );
   console->addCommand( NewActionMapType,        "icNewActionMapType",       this, 0 );
   console->addCommand( ActionAllowed,           "icActionAllowed",          this, 0 );
}

//@WRITTEN 0x0040dd68 InputConfig::Plugin::consoleCallback
const char *Plugin::consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] )
{
   switch( id )
   {
      case DefaultButtonAction:
         if( argc == 5 || argc == 6 )
         {
            Int32 tag;
            SSIcButtonEntry entry;

            if( !parseActionTag( argv[ 1 ], &tag ) )
               break;
            if( !parseBoolString( argv[ 2 ], &entry.makeBreakPaired ) )
               break;
            entry.makeValue  = (float) atof( argv[ 3 ] );
            entry.breakValue = (float) atof( argv[ 4 ] );
            entry.moreInfoDesc = argc == 6 ? stringTable.insert( argv[ 5 ], false ) : 0;
            if( !appendButtonEntry( this, tag, entry ) )
               break;
            return "true";
         }
         else
            con->printf( "icDefaultButtonAction(<action tag>, <make-break paired>, <make value>, <break value>, <optional moreInfoDesc>);" );
         break;

      case DefaultAxialAction:
         if( argc == 7 || argc == 8 )
         {
            Int32 tag;
            SSIcAxialEntry entry;

            if( !parseActionTag( argv[ 1 ], &tag ) )
               break;
            if( !parseBoolString( argv[ 2 ], &entry.axisFlipped ) )
               break;
            entry.deadzone = (float) atof( argv[ 3 ] );
            entry.scale    = (float) atof( argv[ 4 ] );
            if( !parseBoolString( argv[ 5 ], &entry.centered ) )
               break;
            if( !parseFalloffType( argv[ 6 ], &entry.rangeType ) )
               break;
            entry.moreInfoDesc = argc == 8 ? stringTable.insert( argv[ 7 ], false ) : 0;
            if( !appendAxialEntry( this, tag, entry ) )
               break;
            return "true";
         }
         else
            con->printf( "icDefaultAxialAction(<action tag>, <axisFlipped>, <deadzone>, <scale>, <centered>, <rangeType;linear;squared;cubed>, <optional moreInfoDesc>);" );
         break;

      case EchoDefaultActionTable:
         printDefaultInputBindings();
         return "true";

      case NewActionMapType:
         // Arm 3: findActionRecordByName on argv[1]; a hit prints "%s already exits" (the
         // original spelling) and returns "false"; a miss allocates the 0x18-byte SSIcActionRecord, interns both
         // names, push_backs it onto the action registry and makes it the plugin's current record (re-read as
         // array[count-1]).  This is the ONLY filler of that registry.
         if( argc == 3 )
         {
            if( findActionByName( argv[ 1 ] ) )
            {
               con->printf( "%s already exits", argv[ 1 ] );
               break;
            }
            SSIcActionRecord *rec = new SSIcActionRecord;
            rec->name = stringTable.insert( argv[ 1 ], true );
            rec->sae  = stringTable.insert( argv[ 2 ], false );
            gSSIcActions.push_back( rec );
            currentAction = gSSIcActions[ gSSIcActions.size() - 1 ];
            return "true";
         }
         else
            con->printf( "icNewActionMapType(<action map desc>, <sae name>);" );
         break;

      case ActionAllowed:
         // Arm 4: no current record prints the precondition; a tag that parses is
         // push_backed onto the current record's vector.
         if( argc == 2 )
         {
            if( !currentAction )
            {
               con->printf( "must first call icNewActionMapType" );
               break;
            }
            Int32 tag;
            if( !parseActionTag( argv[ 1 ], &tag ) )
               break;
            currentAction->allowed.push_back( tag );
            return "true";
         }
         else
            con->printf( "icActionAllowed(<action tag>);" );
         break;
   }
   return "false";
}

//-------------------------------------------------------------------------
// NULL is rejected; the string is parsed with atol; ZERO is the failure sentinel, which works
// because atol returns 0 on a bad string and 0 is not a valid tag.  The out value is written before the zero
// test, and the diagnostic goes to the plugin's own console.
//-------------------------------------------------------------------------
//@WRITTEN 0x0040e0a4 InputConfig::Plugin::parseActionTag
bool Plugin::parseActionTag( const char *in_str, Int32 *out_tag )
{
   if( !in_str )
      return false;
   *out_tag = atoi( in_str );
   if( *out_tag == 0 )
   {
      console->printf( "invalid action tag" );
      return false;
   }
   return true;
}

//-------------------------------------------------------------------------
// stricmp against "true" and "false", storing a byte.  Anything else leaves the destination
// untouched and returns false, with no diagnostic.
//-------------------------------------------------------------------------
//@WRITTEN 0x0040e0ec InputConfig::Plugin::parseBoolString
bool Plugin::parseBoolString( const char *in_str, bool *out_val )
{
   if( !in_str )
      return false;
   if( !stricmp( in_str, "true" ) )
      *out_val = true;
   else if( !stricmp( in_str, "false" ) )
      *out_val = false;
   else
      return false;
   return true;
}

//-------------------------------------------------------------------------
// three stricmp arms, each storing an immediate through the out
// pointer -- "linear" 0, "squared" 1, "cubed" 2, the consecutive entries
// of one packed string run.  A null input or no match returns false without writing the out parameter.
//-------------------------------------------------------------------------
//@WRITTEN 0x0040e134 InputConfig::Plugin::parseFalloffType
bool Plugin::parseFalloffType( const char *in_str, Int32 *out_type )
{
   if( !in_str )
      return false;
   if( !stricmp( in_str, "linear" ) )
      *out_type = IcFalloffLinear;
   else if( !stricmp( in_str, "squared" ) )
      *out_type = IcFalloffSquared;
   else if( !stricmp( in_str, "cubed" ) )
      *out_type = IcFalloffCubed;
   else
      return false;
   return true;
}

}   // namespace InputConfig


//----------------------------------------------------------------------------------------------
//
// The action registry.
//   IcNewActionMapType / icActionAllowed now fill gSSIcActions with the
//   original 0x18-byte records, from arms 3 and 4 of con_icDefaultButtonAction; the invented
// name-keyed array they used to fill is gone.  gSSIcMapTypes (Int32-keyed, two
//   sub-vectors of 16- and 20-byte entries) is a different registry and stays separate.
//
//----------------------------------------------------------------------------------------------


Vector<SSIcActionMapType *> gSSIcMapTypes;
Vector<SSIcActionRecord *> gSSIcActions;


bool appendButtonEntry( void *unusedEax, Int32 key, SSIcButtonEntry entry )
{
   // The call passes the register arguments through untouched since the entry.
   SSIcActionMapType *const rec = findOrCreateMapType( unusedEax, key );

   // The first sub-vector.  The 16-byte stride is a shift and the by-value argument is copied in with a
   // block move.
   rec->buttons.push_back( entry );

   return true;
}


bool appendAxialEntry( void *unusedEax, Int32 key, SSIcAxialEntry entry )
{
   SSIcActionMapType *const rec = findOrCreateMapType( unusedEax, key );

   // The second sub-vector, and a different resize.
   // The stride is computed the other way: a multiply by 5 with a *4 folded into the addressing mode
   // gives 20, where B3 uses a shift.
   // The two bodies are written side by side and neither is copied from the other.
   rec->axial.push_back( entry );

   return true;                                        // Always
}


//@WRITTEN 0x0040e224 findOrCreateMapType
SSIcActionMapType *findOrCreateMapType( void *, Int32 key )
{
   // The key is forwarded into B1's first register argument and the found record returned.
   SSIcActionMapType *found = findMapType( key );

   if( found )
      return found;

   //---------------------------------------------------------------------------------------
   // The 0x24-byte record is allocated with operator new, a null test skips BOTH constructors, then
   // control converges with the success path.
   //
   // That is exactly what `new T` EMITS: operator new, a null test around the constructor, and an
   // unguarded member store after it.  The two arguments of 5 are inc/tVector.h's
   // `VectorDefaultBlockSize = 5` arriving as a default argument.  THE NULL path therefore stores
   // through a null pointer, as in the original, and is not guarded here either.
   //---------------------------------------------------------------------------------------
   SSIcActionMapType *rec = new SSIcActionMapType;

   rec->key = key;

   // push_back: `inc [count]`, capacity test after the increment, resize
   // with the already-incremented count, `array[count-1] = p`.
   gSSIcMapTypes.push_back( rec );

   // RE-READS array[count-1] through both globals rather than returning the local pointer.  Cluster A
   // returns its pointer directly.  The two differ and both are transcribed as they stand -- this is
   // not redundant code to simplify.
   return gSSIcMapTypes[ gSSIcMapTypes.size() - 1 ];
}


SSIcActionMapType *findMapType( Int32 key )
{
   // The array base is loaded ONCE, outside the loop, and walked as a cursor.  Only the count is
   // re-read.
   Int32 i;
   for( i = 0; i < gSSIcMapTypes.size(); i++ )
   {
      if( key == gSSIcMapTypes[ i ]->key )
         return gSSIcMapTypes[ i ];
   }

   return 0;
}


SSIcActionRecord *findActionByName( const char *name )
{
   Int32 i = 0;

   while( i < gSSIcActions.size() )
   {
      // Indexed, and the array base is re-read every pass, unlike B1's cursor.
      // THE RECORD'S own name is the first argument and the wanted name is the second.  The wanted name is
      // pushed first and the record's second, and cdecl pushes right to left.  Swapping them negates the
      // result invisibly.
      if( !stricmp( gSSIcActions[ i ]->name, name ) )
         return gSSIcActions[ i ];   // array[i] RE-LOADED

      i++;
   }

   return 0;
}


namespace InputConfig {

// One console line per map type of the registry: its name tag, then its button and axial
// default counts.  Goes to the global console, not the plugin's.
//@WRITTEN 0x0040e310 InputConfig::Plugin::printDefaultInputBindings
void Plugin::printDefaultInputBindings()
{
   for( Int32 i = 0; i < gSSIcMapTypes.size(); i++ )
   {
      Console->printf( "%s num: def button: %d: def axial: %d",
                       SimTagDictionary::getString( gSSIcMapTypes[ i ]->key ),
                       gSSIcMapTypes[ i ]->buttons.size(),
                       gSSIcMapTypes[ i ]->axial.size() );
   }
}

}   // namespace InputConfig
