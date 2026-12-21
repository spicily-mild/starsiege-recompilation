//--------------------------------------------------------------------------------------------
#include <ssFxDetail.h>
#include <console.h>
#include <simExplosion.h>
#include <simdebris.h>
#include <simFire.h>
#include <simPlanet.h>
#include <simSky.h>
#include <simGuiCanvas.h>
#include <ssControlAxis.h>
#include <simTerrain.h>
#include <ssDetailPreferences.h>
// Timed interpolation advance (8,745 calls) -- reimplemented from Starsiege.exe.
//
// Each entry drives one output value from a shared input, through a piecewise-linear curve with
// three control points.  Every frame the entry's accumulator advances by rate*scale*dt, clamped
// into [0, cap*dt], and the resulting position selects one of five cases.
//
// The parameter order comes from the stack layout: with all three arguments floats, none can go
// in a register under -pr, and __fastcall pushes them LEFT to right -- so the LAST parameter ends
// up at the first stack slot and the first at the last.  (Established by drawBitmapQuad, where getting this
// backwards produced correctly-sized but wrong code.)
//--------------------------------------------------------------------------------------------

// The three detail tables and their InterpSets are statics of the preferences module (ssCpuPreferences.cpp,
// staticInit_detailPrefs).
// The outputs they drive are statics of the units that read them (simSky, simStarField,
// ssVehicleRenderImage, ssFootprints, ssWeapon); this file only advances them.

//@ 0x004bf94c
void InterpSet::advanceTimedInterpolations(float in_now, float in_scale, float in_dt)
{
   //-----------------------------------------------------------------------------------------
   // Skip the whole update when the input has not moved AND the last update was recent.  The
   // "has not moved" test is the engine's IsEqual (types.h: (a-b)^2 < EQUAL_F^2 = 1e-12), and
   // the staleness bound is 0.1 -- so a static input still refreshes ten times a second.  The
   // inline's parameters and its a-b are the three float slots, and its result
   // is the bool tested in dl.
   //-----------------------------------------------------------------------------------------
   if (IsEqual( lastInput, input ) && lastTime + 0.1 > in_now)
      return;

   lastInput = input;
   lastTime  = in_now;

   InterpEntry* pEntry = entries;

   for (int i = 0; i < count; i++, pEntry++) {
      pEntry->accum += pEntry->rate * in_scale * in_dt;

      float ceiling = pEntry->cap * in_dt;

      if (pEntry->accum > ceiling)
         pEntry->accum = ceiling;
      else if (pEntry->accum < 0.0f)
         pEntry->accum = 0.0f;

      float pos = input + pEntry->accum;
      float t;

      if (pos > 1.0f)
         pos = 1.0f;

      if (pEntry->lo < 0.0f) {
         //-----------------------------------------------------------------------------------
         // Boolean form: a negative low control point means the output is a single BYTE, set
         // from whether the position has reached the high control point.  The original code
         // stores 1 or 0 as a byte, not a float.
         //-----------------------------------------------------------------------------------
         if (pos >= pEntry->hi)
            *(char*)pEntry->pOut = 1;
         else
            *(char*)pEntry->pOut = 0;
      } else if (pos < pEntry->lo) {
         *(float*)pEntry->pOut = pEntry->valLo;
      } else if (pos > pEntry->hi) {
         *(float*)pEntry->pOut = pEntry->valHi;
      } else {
         float mid = (pEntry->lo + pEntry->hi) * 0.5f;

         if (pos > mid) {
            t = (pos - mid) / (pEntry->hi - mid);
            *(float*)pEntry->pOut = t * pEntry->valHi + (1.0f - t) * pEntry->valMid;
         } else {
            t = (pos - pEntry->lo) / (mid - pEntry->lo);
            *(float*)pEntry->pOut = t * pEntry->valMid + (1.0f - t) * pEntry->valLo;
         }
      }
   }
}
