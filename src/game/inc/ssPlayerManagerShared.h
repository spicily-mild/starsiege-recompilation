#ifndef _SSPLAYERMANAGERSHARED_H_
#define _SSPLAYERMANAGERSHARED_H_

//
// ssPlayerManagerShared.h -- state and helpers of PlayerManager.cpp that other files reach: the
// slot-to-vehicle accessors, the match limits, and the file's formerly static helpers.
// Declarations only; the definitions stay in PlayerManager.cpp.
//
// Include after PlayerManager.h, herc.h, ssWeaponArray.h.
//
// The match limits the end-of-match rule reads are gServerSettings.fragLimit / spawnLimit.
#include <ssServerSettings.h>

extern "C" void  ssHercApplyDefinitionDefaults( Herc *herc, const void *record );
extern "C" Int32 ssFvhApplyMountTypeList( const UInt8 *bytes, Int32 len, void *weaponArray );

#endif
