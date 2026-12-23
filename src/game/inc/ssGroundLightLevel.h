#ifndef _SS_GROUND_LIGHT_LEVEL_H_
#define _SS_GROUND_LIGHT_LEVEL_H_

class TMat3F;
class SimContainer;
namespace TS { class ShapeInstance; }

// writes a sampled ground-light level through out and reports whether it found one.
bool sampleGroundLightLevel( float *out, const TMat3F *transform,
                               TS::ShapeInstance *shape, SimContainer *container );

#endif
