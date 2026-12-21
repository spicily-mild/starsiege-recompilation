//
// ssComputerSubsystem.cpp -- the computer subsystem module of the original: the record's constructor,
// its threshold and scaled-value accessors, bindComputer, the computer type registry with its
// find-or-create, and the unit's static initialiser.
//
#include <ssSubsystemQueries.h>
#include <simBase.h>
#include <new.h>
#include <string.h>
#include <ssSubsysSensor.h>
#include <ssLocoState.h>
#include <ssSubsystemState.h>
#include <ssSubsystemAccessors.h>
#include <ssSubsystemRecords.h>
#include <applyLoadoutSlot.h>
#include <ssVehicleClass.h>

// Sets typeRow and damageEntry = 0.  invMaxHits is not written.
//@WRITTEN 0x0040f204 SSVehComputerRecord::SSVehComputerRecord
SSVehComputerRecord::SSVehComputerRecord()
{
   typeRow = 0;
   damageEntry = 0;
}

//=============================================================================================
//
//   Cluster B -- the shared guard, written once
//
//=============================================================================================
//
// The same fifteen bytes of guard sit at the head of all six cluster-B bodies.
// ScaledValueB8 and B4 spell the guard as one `if` (both branch straight to the exit;
// a static function or a bool inline here makes bcc32 emit a call or an extra bool conversion and loses those arms).
// The six original emissions differ only in which register holds the record and whether the result
// is materialised into AL before being tested -- a register-allocation difference with no
// behaviour attached.  Written once here, deliberately: six copies of a three-part guard is six
// chances to transpose the two flags, and transposing them reads a pointer as a bool.
//
// The destroyed flag is tested for zero, not for non-ZERO: the live arm
// is the one taken when the byte is clear.
//
static inline bool componentIntact( const ComputerDefinition *def, const SSComputerRecord *rec )
{
   return !( !def || !rec->damageEntry || rec->damageEntry->queued );
}

//
// The product every cluster-B accessor forms first: the installed item's own scalar times the
// record's precomputed scale.  The scale multiply and its five twins.
//
static inline float healthFraction( const SSComputerRecord *rec )
{
   return rec->damageEntry->curHits * rec->invMaxHits;
}

//=============================================================================================
//
//   ssSSHasSufficientCharge / _bc / _c0 / ssSubsystemDemandExceedsReserve_c4
//   67 code + 0 align + 0 pool = 67 real bytes EACH.  No pool: there is no constant in any of them.
//
//=============================================================================================
//
// One shape at four displacements.  The arithmetic is written once; the four entry points are kept
// because four different consumers call four different entry points, and because collapsing them
// would make the next reader believe the image has one function here when it has four.
//
// A NaN on either side answers FALSE: a strict greater-than is false when the compare is unordered, and
// writing the test as `>` reproduces exactly that from this compiler.  Writing it as `!(a <= b)` would not.
//

//@WRITTEN 0x0040f210 SSComputerRecord::exceedsAutoThreshold
bool SSComputerRecord::exceedsAutoThreshold()
{
   const ComputerDefinition *def = typeRow;

   return componentIntact( def, this ) && healthFraction( this ) > def->autoThreshold;
}

//@WRITTEN 0x0040f254 SSComputerRecord::exceedsLeadThreshold
bool SSComputerRecord::exceedsLeadThreshold()
{
   const ComputerDefinition *def = typeRow;

   return componentIntact( def, this ) && healthFraction( this ) > def->leadThreshold;
}

//@WRITTEN 0x0040f298 SSComputerRecord::exceedsLabelsThreshold
bool SSComputerRecord::exceedsLabelsThreshold()
{
   const ComputerDefinition *def = typeRow;

   return componentIntact( def, this ) && healthFraction( this ) > def->labelsThreshold;
}

//@WRITTEN 0x0040f2dc SSComputerRecord::exceedsClosestThreshold
bool SSComputerRecord::exceedsClosestThreshold()
{
   const ComputerDefinition *def = typeRow;

   return componentIntact( def, this ) && healthFraction( this ) > def->closestThreshold;
}

//=============================================================================================
//
//   SSComputerRecord::scanRange   45 code + 3 align + 4 pool = 52 real bytes
//
//=============================================================================================
//
// It is the function's only constant and it is the early-out value.
float SSComputerRecord::scanRange()
{
   const SSComputerRecord *rec = this;

   if( !rec->typeRow || !rec->damageEntry || rec->damageEntry->queued )
      return 0.0f;

   // Three operands, left to right in the instruction order:
   // the entry's current level, then the this's scale, then the definition's field.
   return healthFraction( rec )
        * rec->typeRow->scanRange;
}

//=============================================================================================
//
//   SSComputerRecord::zoomFactor   77 code + 3 align + 12 pool = 92 real bytes
//
//=============================================================================================
//
// The 0.6f is BOTH the early-out and the weight on the (1 - v) term, which is what makes the two
// exits continuous at v == 0; that continuity is the check that caught the superseded formula.
//
// The original body opens with a bare push of a scratch dword and closes each return with its pop.  That
// dword is a scratch SLOT, not an argument: v is stored to it and read back twice,
// because the expression needs v in two places and the x87 stack
// cannot hold it across the load of 1.0f.  It is a register-allocation artefact and is not
// modelled.
float SSComputerRecord::zoomFactor()
{
   const SSComputerRecord *rec = this;

   if( !rec->typeRow || !rec->damageEntry || rec->damageEntry->queued )
      return 0.6f;

   const float v = healthFraction( rec )
                 * rec->typeRow->zoom;

   // 0.2f*v + 0.6f*(1.0f - v), which IS 0.6f - 0.4f*v.  NOT `0.6f + (1.0f - v*0.2f)*0.6f`.
   // The retracted form is kept, named, at; the operand at
   // That operand is the stack slot holding v, not a pool constant.  Written in the instruction order
   // -- the v*0.2f term is formed first and added LAST by the final add --
   // rather than in the algebraically simpler 0.6f - 0.4f*v, because the two differ in rounding.
   return ( v * 0.2f ) + ( ( 1.0f - v ) * 0.6f );
}

VectorPtr<MountableDefinition *> gSsComputerRegistry;

//@WRITTEN 0x0040f3b0 SSComputerRecord::bindComputer
void SSComputerRecord::bindComputer( Int32 key, Damage::Component *entry )
{
   typeRow = 0;
   damageEntry = 0;
   invMaxHits = 0;
   for( Int32 i = 0; i < gSsComputerRegistry.size(); i++ )
      if( key == gSsComputerRegistry[ i ]->id )
      {
         typeRow = (ComputerDefinition *) gSsComputerRegistry[ i ];
         damageEntry = entry;
         if( damageEntry && damageEntry->maxHits > 0.01f )
            invMaxHits = 1.0f / damageEntry->maxHits;
         break;
      }
}

//---------------------------------------------------------------------------------------------
// newComputer's own stores, the DatPlugin arm (argc 9; ssDatPlugin.cpp):
//   key = atol(argv1) -> rec = findOrCreateTableEntry( key ) (a record flagged as a computer);
//   rec.key = key; rec's mountable type = findMountableTypeByName( argv2 ); one ratio = atof( argv3 ) -- and
//   the arm abandons (jump to its end) when it is > 1.0 or < 0.0;
//   another = atof( argv4 ); four more from argv5..8: first letter 't' -> 0.0,
//   'f' -> 2.0 (0x40000000), otherwise atof; then registerOrReplaceEntry( key, rec ) into the
//   component registry (ssComponentRegisterOrReplace), and the plugin's current entry = rec.
//   The key is what the search compares, so this is what the computer bind finds.  The one from
// (argv7, targetClosest) is what gate compares the computer entry's health fraction
// against: 't' (0.0) lets any live computer target, 'f' (2.0) never does -- datComputer rows 800 'f',
// 801/802 't'.
//---------------------------------------------------------------------------------------------
extern "C" void *ssComputerFindOrCreate( Int32 key )
{
   for( Int32 i = 0; i < gSsComputerRegistry.size(); i++ )
      if( key == gSsComputerRegistry[ i ]->id )
         return gSsComputerRegistry[ i ];
   MountableDefinition *rec = new ComputerDefinition;
   gSsComputerRegistry.push_back( rec );
   return rec;
}
