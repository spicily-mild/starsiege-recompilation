#ifndef _SSINPUTCONFIG_H_
#define _SSINPUTCONFIG_H_

//
// ssInputConfig.h -- five original addresses behind con_icDefaultButtonAction, 362 bytes:
//
//     FindMapType          39 B, a leaf
//     FindOrCreateMapType  134 B
//     AppendButtonEntry    65 B, `ret 0x10`
//     AppendAxialEntry     65 B, `ret 0x14`
//     FindActionByName     59 B
//
// The allocator is ::operator new (ssAreaSurfaceHooks.cpp); the six tVector entry points are Vector<T>
// out of tVector.h, template instances and not primitives. sizeof(SSIcActionMapType) == 0x24
// (`push 0x24`), and the constructor's block-size argument of 5 is
// tVector.h's VectorDefaultBlockSize arriving as a default argument.
//

#include <base.h>
#include <tVector.h>
#include <simConsolePlugin.h>

// B3's and B4's by-value arguments, and the two sub-vectors' element types. The sizes: 16 from B3's
// its copy of four dwords and the resize with element size 16; 20 from B4's
// its copy of five dwords and the resize with element size 20.
// The fields are the ones con_icDefaultButtonAction fills (arms 0 and 1 of the callback) in argument
// order; the parameter names are the original usage strings' own.
struct SSIcButtonEntry
{
   bool         makeBreakPaired;     // argv[2], parseBoolString
   float        makeValue;           // argv[3], atof
   float        breakValue;          // argv[4], atof
   const char  *moreInfoDesc;        // argv[5] interned (case-insensitive), 0 when absent
};

enum { IcFalloffLinear, IcFalloffSquared, IcFalloffCubed };

struct SSIcAxialEntry
{
   bool         axisFlipped;         // argv[2]
   bool         centered;            // argv[5]
   float        deadzone;            // argv[3]
   float        scale;               // argv[4]
   Int32        rangeType;           // argv[6], SSIcFalloffType ("linear;squared;cubed")
   const char  *moreInfoDesc;        // argv[7] interned, 0 when absent
};

// The record findOrCreateMapType allocates: it holds two sub-vectors, each constructed in place.
struct SSIcActionMapType
{
   Int32                    key;
   Vector<SSIcButtonEntry>  buttons;    // element 16 bytes
   Vector<SSIcAxialEntry>   axial;      // element 20 bytes
};

// findActionByName's element; it reads only `name` (handed to _stricmp as a char*).
// The writer is icNewActionMapType, arm 3 of con_icDefaultButtonAction: it allocates the 24-byte
// record, constructs the tVector with block 5, then stores StringTable::insert(argv[1], flag 1) in `name` and
// StringTable::insert(argv[2], flag 0) in `sae`.  `sae` is the ".sae" name
// that createActionMaps turns into "newActionMap( herc );"; the vector's elements are
// icActionAllowed's tags (arm 4).
struct SSIcActionRecord
{
   const char    *name;                 // interned, case-sensitive insert
   const char    *sae;                  // interned, case-insensitive insert
   Vector<Int32>  allowed;              // icActionAllowed tags, tVector block 5
};

// The two original globals, as the tVectors the five bodies walk (array = count + 0x0c, after
// tVector.h's `int element_count; int array_size; short block_size; short flags`).
//     gSSIcMapTypes   count, capacity, array
//     gSSIcActions    count, array
extern Vector<SSIcActionMapType *> gSSIcMapTypes;
extern Vector<SSIcActionRecord *> gSSIcActions;

// Takes the key. The array base is hoisted once and walked as a cursor and only the count is
// re-read; a similar search elsewhere re-reads both, so they are not merged.
SSIcActionMapType *findMapType( Int32 key );

// Takes the key and an unused argument; the unused parameter is kept because dropping it changes
// the calling convention.
SSIcActionMapType *findOrCreateMapType( void *unusedEax, Int32 key );

// The callee pops the stack arguments (`ret 0x10` and `ret 0x14`).  The register arguments are
// forwarded into findOrCreateMapType untouched.  Both return true unconditionally, and the caller
// tests it anyway.
bool appendButtonEntry( void *unusedEax, Int32 key, SSIcButtonEntry entry );
bool appendAxialEntry ( void *unusedEax, Int32 key, SSIcAxialEntry  entry );

// Takes the name. Walks the other vector. _stricmp is cdecl, arguments right to left:
// The wanted name is the second argument and the record's
// name the first; reversing them negates the result, which a zero test cannot see.
SSIcActionRecord *findActionByName( const char *name );

// InputConfig::Plugin, EarthSiegeGame::init's 24th registration: allocated with operator new, with a
// constructor and an RTTI descriptor.  The vtable is consoleCallback, ~Plugin,
// SimConsolePlugin::setManager, init, then its own empty startFrame and endFrame.  One member beyond
// SimConsolePlugin's: the record icNewActionMapType made last.  The four parse/print helpers are
// non-virtual members (this arrives in a register on every call).
namespace InputConfig
{
   class Plugin : public SimConsolePlugin
   {
   public:
      // The ids init registers; arm n of consoleCallback.
      enum Command { DefaultButtonAction, DefaultAxialAction, EchoDefaultActionTable, NewActionMapType, ActionAllowed };

      Plugin();
      virtual ~Plugin();
      virtual const char *consoleCallback( CMDConsole *con, int id, int argc, const char *argv[] );
      virtual void init();
      virtual void startFrame();
      virtual void endFrame();

   private:
      SSIcActionRecord *currentAction;      // what icActionAllowed appends to; 0 until icNewActionMapType

      bool parseActionTag( const char *in_str, Int32 *out_tag );
      bool parseBoolString( const char *in_str, bool *out_val );
      bool parseFalloffType( const char *in_str, Int32 *out_type );
      void printDefaultInputBindings();
   };
}


#endif
