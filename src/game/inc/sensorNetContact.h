#ifndef _SSSENSORNETCLOSE_H_
#define _SSSENSORNETCLOSE_H_

#include <base.h>
#include <types.h>


//
// sensorNetContact.h -- the records read by two functions of ssSensorNet.cpp, whose names are
// those of ssSensorNet.h:
//
//     Sensor::refreshRange   115 B of code, 120 B with its pool
//     Sensor::selectContactCode   409 B of code, 436 B with its pools
//
// The pools hold 1.0f, 0.001 (a double, eight bytes), 1000.0f, 1.0f, 0.0f and 2^-32; 0.1f at
// is an immediate. DeltaTimer::set(float,bool,float) and
// Random::getInt.
//

// The columns of a sensor mode row (SSSensorModeRow::values) the contact-code function reads: the
// base chance added to the signature sum, then slot i, the weight of query flag bit i (bits 7 and 9
// are scaled by the query).
enum
{
   SS_SNC_BASE_CHANCE = 0,
   SS_SNC_SIGNATURE   = 2
};

// The bits of the query's flag dword that the contact-code function reads. It is one
// dword read two ways (a byte test of 0x4 and a dword load), so the force bit
// is bit 10 of the word whose bits 0..9 drive the signature. Bits 7 and 9 carry a multiplier
// (two query fields); the others are plain adds.
enum
{
   SS_SNC_SIG_BIT0        = 0x00000001L,
   SS_SNC_SIG_BIT1        = 0x00000002L,
   SS_SNC_SIG_BIT2        = 0x00000004L,
   SS_SNC_SIG_BIT3        = 0x00000008L,
   SS_SNC_SIG_BIT4        = 0x00000010L,
   SS_SNC_SIG_BIT5        = 0x00000020L,
   SS_SNC_SIG_BIT6        = 0x00000040L,
   SS_SNC_SIG_BIT7        = 0x00000080L,
   SS_SNC_SIG_BIT8        = 0x00000100L,
   SS_SNC_SIG_BIT9        = 0x00000200L,
   SS_SNC_FORCE_CONTACT   = 0x00000400L
};

// The original global Random, called directly by Sensor::selectContactCode. Nothing
// traces its seeder, so it is constructed with inc/m_random.h's default seed: the algorithm is the
// original one, the sequence is not.
class Random;
extern Random ssSensorRandom;

#endif
