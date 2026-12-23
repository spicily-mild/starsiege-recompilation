#ifndef _SSANIMSELECT_H_
#define _SSANIMSELECT_H_
class Herc;

//
// ssAnimSelect.h -- three members of the herc's animation-sequence family: the two that decide which
// sequence and playback rate the shape thread carries, and the one that installs the decision and
// advances the thread.
//
//    Herc::animApplySelectedSequence      56 B; byte-identical copies
//    SsArAdvanceAnimationAndResetRoot    254 B; declared by ssAnimRate.h
//    SsArSelectMovementAnimSequence      685 B; declared by ssAnimRate.h; recursive
//
// None has a direct caller: they are reached through a table of function pointers,
// indexed by movement mode (stride 24 bytes, two pointers eight bytes apart per row). The column is
// chosen by a test of bit 1 of the herc's flag byte: clear takes the server column, set the client
// one.
//
// takes the sequence index in a register (-1 leaves it alone): a one-parameter declaration
// compiles and links but stops the animation switching sequence.
//
#include <types.h>

// ssAnimRate.h declares, and brings in ssLocoTerrain.h with
// ssLtApplyAnimSequenceChange( void *, bool ).
#include <ssAnimRate.h>

// ssResetRootDeltaTransform (and its three other emissions) and the herc offsets
// cacheSequenceTimings writes.
#include <ssSequenceTimings.h>

// SSAnimTickOps -- the engine entry points this file needs are members of it.
#include <ssAnimTick.h>


// Herc::animComputeSequenceAndRate (herc.h), __fastcall( the herc, a float
// *rateOut, an Int32 *seqOut, all in registers ). It first stores `*seqOut = -1` and `*rateOut = herc[ 0xc5c +
// herc[0xc54] * 4 ]`, the per-mode inverse speed cacheSequenceTimings caches.
// Takes the herc, defined in ssAnimSequence.cpp.
// Herc::animSetSequenceAndRate (herc.h), __fastcall( herc, sequence in registers ).

// Takes the herc.

#endif // _SSANIMSELECT_H_
