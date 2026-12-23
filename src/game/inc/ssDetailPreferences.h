#ifndef _SS_DETAIL_PREFERENCES_H_
#define _SS_DETAIL_PREFERENCES_H_

#include <types.h>

// Outputs of the original sceneryDetail interpolation set.
extern float ssScenerySkyDetail;
extern float ssSceneryShadowShapeDetailScale;
extern float ssSceneryShadowPerspectiveScale;
extern float ssSceneryShadowSize;

// Outputs of the original vehicleDetail interpolation set.
extern float ssVehicleShapeDetailScale;
extern float ssVehicleShadowRenderFactor;
extern float ssVehicleShadowDetailScale;
// The original reader is in animation-bound, point-array, and animation-trigger paths;
// those source consumers are still unrecovered in this tree.
extern float ssVehicleAnimationDetail;

struct InterpEntry                           // 0x24 bytes
{
   float  lo;                                // low control point; negative selects the
                                             //        boolean form below
   float  hi;                                // high control point
   float  valLo;                             // value at or below lo
   float  valMid;                            // value at the midpoint
   float  valHi;                             // value at or above hi
   void*  pOut;                              // where the result is written: a float, or a byte for the boolean form
   float  cap;                               // ceiling on the accumulator, scaled by dt
   float  rate;                              // accumulator advance per unit time
   float  accum;
};

class InterpSet
{
public:
   int          count;
   InterpEntry* entries;
   float        lastInput;
   float        lastTime;
   float        input;

   InterpSet( int n, InterpEntry *e, float last, float time, float in ) : count( n ), entries( e ), lastInput( last ), lastTime( time ), input( in ) {}

   void advanceTimedInterpolations(float in_now, float in_scale, float in_dt);
};
// The three detail sets (statics of the original's detail-preference module..) and the
// two floats main.cpp owns.
extern InterpSet ssFxDetailSet;
extern InterpSet ssSceneryDetailSet;
extern InterpSet ssVehicleDetailSet;
extern float ssPrefAutoDetail;
extern float ssFxAverageFrame;

void registerPreferences();

#endif
