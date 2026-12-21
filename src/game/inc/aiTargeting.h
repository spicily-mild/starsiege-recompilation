#ifndef _SSAISTATENETCLOSE_H_
#define _SSAISTATENETCLOSE_H_

#include <types.h>
#include <m_point.h>
#include <ssAiStateNet.h>
#include <simBase.h>

//
// aiTargeting.h -- callees of Vehicle::aiEvaluateStateNetwork (ssAiStateNet.h) defined in
// aiTargeting.cpp: (65 B of code, 76 B with its
// pool of 1e-12f and 0.0f) and. They call m_Point3F_len from inc/m_point.h
// rather than a spelling of their own: one name per address.
//

namespace SSAiStateNetCloseLayout
{
   enum
   {
      FlagVisible10000   = 0x00010000,
      FlagVehicle200     = 0x00000200,
      FlagTurret800000   = 0x00800000,
      FlagOther1000      = 0x00001000
   };
}

Int32 indexOfIdInTrackedObjects( SimObject *object, Int32 id );

#endif //_SSAISTATENETCLOSE_H_
