#ifndef _SSDAMAGEMATERIALS_H_
#define _SSDAMAGEMATERIALS_H_

#include <ts_material.h>

//
// The four damage-state materials.  See.
//

enum { SS_NUM_DAMAGE_MATERIALS = 4 };

// This struct was shifted by 12 bytes AND 12 bytes short until. It read
//
//     UInt32 flags;       // 0x202 for all four
//     UInt32 field8;      // 0xfd  for all four
//     UInt8  r, g, b, a;  // the colour
//
// -- three fields, sizeof 12, from taking as the first record's origin.  The true origin
// is and the true size is 0x4c, so the array stride was wrong by a factor of six and the
// struct could not be used as a layout at all.  The original operator= copies the 64-byte run from the colour on and every one of
// the four consumers hard-codes a base 12 bytes below the flags word.
//
// It is a 76-BYTE material with a 12-byte header, not a 12-byte record.  The payload
// is the engine's existing TS::Material::Params type: the original copyFrom copies exactly
// these 64 bytes from the colour to the end.



extern TS::Material g_ssDamageMaterials[ SS_NUM_DAMAGE_MATERIALS ];
extern UInt8 g_ssDamageMaterialsInitialized;

void initDamageMaterials( void );

// The table, built on first use (StaticShape::applyDamageMaterialOverride: the base is loaded as a
// value, a load of the table's address, and the element offset added to it).
inline TS::Material *getDamageMaterials( void )
{
   if( !g_ssDamageMaterialsInitialized )
      initDamageMaterials();
   return g_ssDamageMaterials;
}

#endif
