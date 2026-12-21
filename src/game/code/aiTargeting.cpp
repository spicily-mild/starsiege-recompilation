//
// aiTargeting.cpp -- the five closed holes of inc/ssAiStateNet.h, plus the two rowless
// callees one of them has.  569 original bytes over seven functions.
//
// READ inc/ssAiStateNetClose.h first.  It carries which rows these are and why they and not the
// other sixty, the code-end-versus-real-extent split for the two functions that own a float pool,
// the one binding (m_Point3F_len) with its positive and negative byte controls, and the offsets.
//
// That is why inc/ssAiStateNet.h writes them without a convention keyword and this file must
// not add one.
//
// GHIDRA'S names are wrong for three of the seven and inc/ssAiStateNet.h already says so at each
// declaration.  The readings that refute them are at the bodies below, not in the header, because
// a refutation belongs next to the instructions that make it.
//

#include <ssAiStateNet.h>
#include <aiTargeting.h>
#include <simBase.h>
#include <ssVehicleClass.h>
#include <weaponArray.h>
#include <turret.h>
#include <simMovement.h>

using namespace SSAiStateNetCloseLayout;


// The original bodies keep their untyped argument in the argument register and index it directly; a typed local copy of it
// takes a register of its own, so each use casts in place.


//=============================================================================================
// ClassifyTargetVisibility   118 bytes, code and real extent both
//=============================================================================================
//
// It classifies nothing and it returns no verdict: every path returns either 0 or
// A WeaponArray pointer.  What it really is, is "the weapon array of this object, IF the object
// is visible and IF that array has mounts" -- a guarded accessor with two class arms.
//
//                                          visibility in the whole function
//
// The three tests reload the type word EACH TIME, and the reload is reproduced.  an address load
// then a load three times over is the original compiler spilling a value it then does not
// use; reading the field once would be the same answer for a single-threaded caller, but it is
// not the same code, and this file's claim is about the code.
//
// The two arms are not symmetric and the asymmetry is original.  The Vehicle arm tests the array
// for NULL and then tests its mount count and answers 0 if either
// fails.  The Turret arm does NEITHER: it returns the weapon array member whatever is in it.
// ssAiStateNet.cpp:92 already reports the consequence -- its caller's integer
// `1 / count` divide is protected on one arm and not the other.  Not repaired here.
//
// IS DEAD.  A two-byte jump sits between the Vehicle arm's register zeroing
// path and the Turret arm's entry and nothing jumps to it; no branch in the 120 bytes targets
// It is in the extent and it cannot execute, so there is no C for it and this
// comment is its transcription.
//
// The flag word passed BY value, so each inlined call stores its own stack copy and converts the result to
// a bool.
static inline UInt32 targetFlagSet( BitSet32 flags, UInt32 mask )
{
   return flags.test( mask );
}

WeaponArray *classifyTargetVisibility( SimObject *simMovement )
{

   if( !targetFlagSet( ( (SimObject *) simMovement )->type, FlagVisible10000 ) )
      return 0;

   if( targetFlagSet( ( (SimObject *) simMovement )->type, FlagVehicle200 ) )
   {
      WeaponArray *weaponArray = ( (Vehicle *) simMovement )->weaponArray;

      if( weaponArray != 0
          && weaponArray->mounts.size() != 0 )
         return weaponArray;

      return 0;
   }
   else if( targetFlagSet( ( (SimObject *) simMovement )->type, FlagTurret800000 ) )
      return ( (Turret *) simMovement )->weaponArray;
   else
      return 0;
}
