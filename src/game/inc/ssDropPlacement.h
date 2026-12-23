#ifndef _SSDROPPLACEMENT_H_
#define _SSDROPPLACEMENT_H_
class Tank;
class Vehicle;

#include <base.h>
#include <ml.h>
#include <tank.h>

//
// ssDropPlacement -- two of computeDropPlacement's callees.
//
//    SelectTurnRateBandForAngle   535 B  -> ssTkSelectTurnRateBandForAngle
//    NoOp_i003                      1 B  -> Tank::onTransformPublished
//
// Both belong to the tank.  computeDropPlacement is the Tank's copy of the per-tick
// movement advance; inc/ssLocoTick.h:249 already declares it as ssTkComputeDropPlacement and marks
// it an honest gap, and was compared against the Herc's
// as a near-identical twin that is 107 bytes longer.  This file supplies two of the
// callees that gap needs; it does not touch either declaration.
//
// Wired since r377a: Tank::computeDropPlacement (ssDropPlacement.cpp) calls both, and the selection is a Tank
// member now.
//

//---------------------------------------------------------------------------------------------
// is the tank'S COPY OF the herc's, and the twin is the strongest evidence here.
//
// inc/ssLocoTerrain.h:457 declares Vehicle::selectTurnRateBandForAngle, "535 real bytes
// against a json span of 544" -- the SAME measured extent as this one.  Read side by side the two
// are the same instruction stream with three substitutions and nothing else:
//
//            Tank        Herc
//     angle  the first set             the second set     ssLocoTerrain.h:112 already records
//                                                           it as "float, read by the herc's"
//     dir    the first set              the second set
//     narrow 25 degrees                 18 degrees
//
// Everything else is shared to the byte: 35 and 40 degrees, 0.3f, the 1.0f/0.5f pool pair, the
// write of 2.0f to coefficient.friction (which ssLocoTerrain.h:74 records for the Herc), the velocity, and two more members,
// and the identical final expression.  The three Tank offsets are each exactly 0x3c below the
// Herc's, so the two classes carry the same run of fields at a fixed displacement.
//
// That is a second derivation and not a re-READING.  Two separately-compiled instances of one
// source function, at addresses 0x6ecd8 apart, agreeing instruction for instruction, is what makes
// the reading below a transcription rather than a plausible interpretation.  The two constants
// that differ are exactly where a reading error would have shown up as a disagreement, and there
// is no third difference for one to hide in.
//
// Do not define Vehicle::selectTurnRateBandForAngle HERE.  It is the HERC function, at a
// different VA, reading different fields, with a different first threshold.  ssLocoTerrain.h
// declares it and calls it; nothing in this tree defines it yet.
// Satisfying that external with this body would be the va-alias mistake in its most convincing
// form -- a near-identical twin that links cleanly and steers wrong at 18 to 25 degrees.
//---------------------------------------------------------------------------------------------
// The production code reads the typed members (tank.h: groundNormal, coefficient.friction, lVelocity,
// desiredSpeed).
// See the .cpp: it really is a single `ret`, and that is not the whole story of
// The twelve bytes

#endif
