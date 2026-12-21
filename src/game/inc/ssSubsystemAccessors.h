#ifndef _SSSUBSYSTEMACCESSORS_H_
#define _SSSUBSYSTEMACCESSORS_H_

//
// ssSubsystemAccessors.h -- guarded accessors over the Vehicle's subsystem binding records
// (defined in code/ssSubsystemAccessors.cpp).  All are Borland __fastcall; the float results come
// back in ST(0).  Float compares are written as the compiler lowered them, so a NaN falls the way
// the original code lets it.
//
// The records differ in the member after the first.  Computer, capacitor and shieldCapacitor (cluster B): typeRow is the
// definition pointer, damageEntry the item, and the guard is "definition bound, item installed, item not
// destroyed" (the item's destroyed byte == 0).  Turbine boost (cluster C): boostActive is a one-byte active flag and
// typeRow is the definition.  The reserve record (0x10 bytes) has the definition in its second dword and
// the component in its third, so neither layout can be reused for it.
//

#include <sim.h>

// guard ? entry[0x1c] * rec[0x00] * def[0xb8] : 0.0f.  Returns a float, not a predicate.

// guard ? 0.6f - 0.4f * v : 0.6f, with v = entry[0x1c] * rec[0x00] * def[0xb4].
// The 0.2f multiplies a separate term that is added at the end (a subtract from the stack holds v).

// The four predicates answer as flags:
//     guard && ( entry[0x1c] * rec[0x00]  >  def[DISP] )
// (strict, so an unordered compare is false).  The bodies differ only in the definition field compared against
// displacement and are four emissions, not one function.  They are
// members of SSComputerRecord (ssSubsystemRecords.h): exceedsAutoThreshold, exceedsLeadThreshold,
// exceedsLabelsThreshold, exceedsClosestThreshold.

// active ? 1.0f + (def[0xb4] - 1.0f) * entry[0x1c] * rec[0x10] : 1.0f.  The guard tests
// the definition pointer and the active byte, not the entry's destroyed flag.

// Turning the subsystem off is unconditional; turning it on stores 0 instead when the
// record's charge is below def[0xbc] (exactly equal is allowed).
class SSTurbineBoostRecord;

// One float argument, on the stack (the callee pops it).  The floor test runs even when
// the drain is skipped.  The shut-off calls SSTurbineBoostRecord::setActiveGuarded first and zeroes the charge
// second, so the callee sees the negative charge.

// A leaf returning a float; the null-definition and zero-divisor checks share one
// early-out that returns 0.0f.

// Clamps in place; the test is `>=`, so an exactly equal reserve is not rewritten.  The capacity
// product is computed twice (second time with the two registers swapped); keep both computations.

// Calls the clamp above for its side effect and reads the numerator afterwards; the
// definition pointer is re-read.

// Two ECM bodies are one body at two addresses, declared in ssSubsysSensor.h as
// SSEnabledRecord::setEcmEnabledState / SSEnabledRecord::setThermalEnabledState and defined in this unit.  The parameter is one byte.

#endif
