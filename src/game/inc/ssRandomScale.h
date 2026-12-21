#ifndef _SSRANDOMSCALE_H_
#define _SSRANDOMSCALE_H_

//
// ssRandomScale.h -- the scale that turns Random::getInt()'s 32 bits into [0, 1): 1 / 2^32.
// The game multiplies by it (the engine's Random::getFloat divides).  The float and double
// literals are two constants: bcc32 pools each at its own width.
//

#define SS_RANDOM_UNIT_F   2.3283064365386963e-10f
#define SS_RANDOM_UNIT     2.3283064365386963e-10

#endif
