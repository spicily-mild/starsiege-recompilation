#ifndef _SSSENSORNET_H_
#define _SSSENSORNET_H_
class Vehicle;
class WeaponArray;
class Weapon;
class SimObject;
class Sensor;
struct SSSensorQuery;

#include <sim.h>
#include <simObjectTypes.h>
#include <simBase.h>
#include <m_point.h>
#include <m_mat3.h>
#include <m_mul.h>
#include <bitset.h>

//
// ssSensorNet -- the sensor and AI-network cluster: three functions, spelled as ssSubsysSensor.h
// declares them.
//
//     updatePartCentroid
//     updateSensorContacts
//     updateWeaponFiring
//
// This header does not include ssSubsysSensor.h: updateSensorContacts returns bool (four distinct
// returns; both original callers discard it) and its third parameter is a byte OR-ed into the
// record's request flags ("force a sweep"), where that header declares `void` and an
// ignorable `Int32 zero`. Borland does not mangle the return type, so both link.
//

// Calling conventions: Borland -pr passes arguments 1-3 in registers and pushes the rest left to
// right; a float is never register-eligible and is pushed in its place. updateSensorContacts is
// __fastcall with four stack dwords (the callee pops 16): the sensor record, the vehicle, the
// request byte, then ( Point3F position, float delta ) on the stack. updatePartCentroid and
// updateWeaponFiring take the vehicle in a register and no stack arguments. The m_Point3F_* and m_asm_cross3
// helpers are __cdecl; EulerF::set( RMat3F const & ) is __fastcall, taking the EulerF
// and the matrix in registers.
//
// Float compares are x87: bcc32 reads the same flag the original code does, so `<`, `<=`, `==` are true
// for a NaN and `>`, `>=`, `!=` false. Each compare is written with the operator whose lowering is the
// original branch: `det * det < 1e-12f` (a NaN determinant is singular, as RMat3F::inverse),
// `p < 1.0f` (a NaN takes the roll), `t->range != rec->cachedRange` and
// `now - w->chargeStart >= t->chargeTime` (a NaN is not charged). The four divisions
// have no zero test, as in the original.
//
// A TMat3F is 52 bytes: updatePartCentroid indexes the node-transform array with `n*13*4`, copies nine
// dwords from the matrix base+4 and three from the position, and tests the flags word for 0x04 (Matrix_HasScale).

// The object fields these functions touch are typed members of Vehicle (sensor record, cloak record,
// reactor block), of WeaponArray / Weapon and of SSSensorQuery below.
enum
{
   // updateWeaponFiring
   SS_SN_MOUNT_COUNT            = 12,
   SS_SN_SFX_CLOAK_TOGGLE       = 0x000706daL, // the sound played on BOTH cloak edges; the reactor pair is 0x706db / 0x706dc

   // updateSensorContacts
   SS_SN_CONTAINER_OBJECT_ID    = 7,
   SS_SN_QUERY_TYPE_SENSOR      = 0x493,
   SS_SN_QUERY_MASK             = 0x00020000L, // the box query's mask word
   SS_SN_LOS_BLOCKER_MASK       = SimTerrainObjectType, // the line query's mask word: terrain blocks line of sight
   SS_SN_SENSOR_MODE_PASSIVE    = 1,           // sensorRecord.mode == 1 (the row's passive mode) adds the line-of-sight test

   // updatePartCentroid
   SS_SN_MSG_SUBCODE_LOST_PART  = 0x13         // SimMessageEvent::message; a sub-code not in
                                               // ssAreaDetach.h's list (6, 0x0c, 0x12, 0x17); its meaning is not known
};

// The float pools; each is read by a DWORD instruction, so each is a single.
                                            // inc/types.h:159 `a*a < equal*equal`, EQUAL_F 1e-6.
#define SS_SN_ONE                1.0f
                                            // LOS ray's end-point z lift.  ONE constant, two uses.
                                            // not ten.


// Sums the aim points of every mounted weapon that has a firing solution, means them,
// transforms the mean into the aim node's local frame and hands the resulting orientation to two
// vehicle vtable slots. Weapons without a solution post a 0x401 message event, one per weapon per call.

// Two independent twelve-mount walks over the same request bitmask, chosen by a manager
// identity test; only the first fires anything.


// Callees, declared by VA and defined elsewhere.

// -- updateWeaponFiring
                                                                       //   discarded
                                                                       //   and, kept at

// -- updatePartCentroid: EulerF::set( RMat3F const & ), is the engine's own (m_euler.h); ssSensorAiModule.cpp's inline forwards to it.

// The contact sort comparator, passed on by address; what it sorts by is not known.

// The global byte, written once per completed sweep from the sensor record.
// Declared only; nothing else in this tree names it.
extern "C" UInt8 gSSSensorQueryByte;


// The record handed to the vehicle's own vtable[0x24] and then to every candidate's.
struct SSSensorQuery
{
   Int32 type;             // 0x493 (SS_SN_QUERY_TYPE_SENSOR)
   Int32 objectType;       // the answering object's SimObject::type, copied whole (fillQueryStateFields); copied nowhere by updateSensorContacts
   UInt8 teamMask;         // the answering vehicle's team mask byte -> the contact's teamMask and gSSSensorQueryByte
   float signatureWeight;  // armour value + the definition's rcs; scaled BY 10 for a highlighted object; the LAST multiplier
                           //        selectSensorContactCode applies to the contact's detection chance
   float ecmScale;         // the ECM sub-object's float when it is installed; zeroed by the caller before the call. selectSensorContactCode
                           //        multiplies by it for signature bit 7
   float diffuserScale;    // the thermal diffuser's float when installed; zeroed by the caller, and first. Multiplied in for signature bit 9
   // The callee writes it: the Vehicle arm fillQueryStateFields builds its
   // flag word there and the StaticShape arm zeroes it. Its bits are the detection
   // signature selectSensorContactCode reads (SSSnQueryFlagBits).
   BitSet32 signatureFlags;
};

#endif
