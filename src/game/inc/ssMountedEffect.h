#ifndef _SSMOUNTEDEFFECT_H_
#define _SSMOUNTEDEFFECT_H_

//
// ssMountedEffect.h -- what a mounted weapon does the instant it fires: spend the shot, set the
// next-ready time, and start the muzzle sound.  See code/ssMountedEffect.cpp.
//
//   StartMountedEffect   421 bytes / 129 instructions
//
// __fastcall, ONE argument (the Weapon in a register), exactly as in the original: the clock, the sound manager
// and the effects gate are all read inside the function, the way the original body reads them.
// An earlier transcription took them as parameters and reported the addToSet call instead of
// making it; every in-game caller then had to supply them, and the one that existed supplied
// nothing, so a original muzzle sound and set membership never happened.
//
// Returns AL: false ONLY when the weapon is not yet ready.  The ammunition (or the energy) is
// spent before that readiness test, as in the original -- an early call still costs a shot.
//
class Weapon;


#endif
