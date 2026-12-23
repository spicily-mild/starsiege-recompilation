#ifndef _SSSELECTIONSET_H_
#define _SSSELECTIONSET_H_

#include <sim.h>
#include <ml.h>

class Turret;

//
// ssSelectionSet and its larger sibling, transcribed from Starsiege.exe.
//
// That note read the membership test in full and stopped because "WHICH class has a vector IS
// NOT ESTABLISHED".  It is now, from the class's own constructor, which is the strongest form of
// this evidence available -- a member's construction site, not a neighbouring field.
//
//     Turret::Turret
//       ...
//
// TWO Vectors, constructed back to back -- 0x10 apart, which is exactly
// sizeof(Vector) for inc/tVector.h's { int count; int size; short block; short flags; T* array; }.
// They are constructed after the base constructor returns and after the vtable stamp, so they are
// Turret's OWN members and not a base class's.  ~Turret destroys the same two.
//
// The vtable corroborates independently of the constructor.  The vtable address is the value
// inc/ssTurretFlyer.h:10 already records for Turret, arrived at from the other direction --
// Turret::processEvent's vtable slot, recovered in that file's batch D and written down
// before this cluster was looked at.
//
//     "The element stride is FOUR bytes, i.e. a vector of pointers, which
//      matches VectorPtr (Vector<void*>) rather than a vector of objects."
//
// The stride cannot decide that -- a void* and a UInt32 are both four bytes -- and the constructor
// settles it two ways, neither of them the stride:
//
//   code   Turret::Turret calls TWO different Vector constructors in one body.  The Vector at
//          gets the Vector<void*> constructor, which ssVehicleDefinition.h:44 already identifies as
//          Vector<void*>::Vector.  The two idsAt members get another constructor instead.  A different
//          instantiation is a different element type; that is what a template emission IS.
// data   a function-ID match against the release libraries, independent of any disassembly reading,
//          names the triple around:
//              Vector<unsigned int>::~Vector()      score 1196.68  n=1
//              Vector<unsigned int>::Vector(short)  score  110.35  n=1
//              Vector<unsigned int>::resize(int)    score  175.39  n=1
//
// So Turret::ownerIds is a `Vector<UInt32>`, and the argument sought is a UInt32.
//
// And the same csv must not be used for the membership test itself.  It is wrong there.  The row
//
//     00448350,FUN_00448350,@SimGui@EditControl@selectionContains$qqrp14SimGui@Control,25.68,1
//
// is where this investigation started and it is a FALSE positive, kept here because it is exactly
// the "tidier story" agent.md section 7 warns about: the tree really does contain
// SimGui::EditControl::selectionContains (build/phoenix/Code/simGuiEditCtrl.cpp:196), it really is
// a linear scan of a Vector for a pointer, and its Vector really is the first member after a base
// class.  Everything fits.  It is still wrong.  What refutes it, and it is cheap:
//
//   * the same mask matches twice.  Another function carries the identical row, identical score, n=1 --
//     and the membership test differ in their operands (the first vector's members against
//     the second's), which is precisely what FID hashing masks out.  A hash that cannot separate
//     two functions in the target cannot identify either.
//   * the neighbourhood is Turret, NOT SimGui.  Turret / ~Turret /
//     taggedClassDtor_Turret bracket the whole run, and between them sit packUpdate,
//     unpackUpdate, updateComponentRotation, computeMountAimAngle, teardownVehicleMounts and
//     resolveOrderTargets.
//
// A 49-byte function of generic shape is the worst case for FID and the best case for a
// constructor: the score says "this code looks like that code", the constructor says "this field
// is that field".  Only the second is evidence about identity.
//
//     Turret::Turret          constructs it
//     ~Turret                 destroys it
//     PushOrClearIdList_408   add-unique / clear-on-zero  (224 B, not in this file)
//     <this file>             membership test
//     RemoveObjectFromList    erase                       (312 B, not in this file)
//
// shows the elements are SimObject ids: after appending `id` it compares it against
// the current target's own id field -- and on a match posts a 0x464
// IssueOrderEvent to itself through vtbl[0x20].
//
// And, Turret's 0x433 SimDamageEvent arm and the reacher for this cluster, uses the
// membership test to gate target acquisition:
//
//     ... hostility table indexed by bitMaskToIndex(this->[0x360]) ...
//     ssTurretSetTarget( this, attacker );
//
// The field is named for its offset anyway.  Two readings fit that gate equally well -- an ignore
// list (ids this turret refuses to engage) and an already-ENGAGED list (ids it has handled) -- and
// nothing read here separates them.  Under this project's standing rule a field whose meaning is
// not established is named for its offset, so it is `idsAt1014` and the observation above lives in
// prose where a reader can weigh it.
//
// IS Turret::shedMountDebris
// -------------------------------------------------------------------------------------------
// It spawns and throws the debris for one weapon mount's item; it is a Turret member now
// (inc/turret.h) and its body, with the five differences from its Vehicle twin
// (Vehicle::shedMountDebris), is in code/ssSelectionSet.cpp.  The constants the two
// share are SSDP_DEBRIS_* in inc/ssDeathPredicate.h.
//

//---------------------------------------------------------------------------------------------
// Takes the Turret and the id sought; returns a flag.
//
// `bool contains( UInt32 id )` over the Vector<UInt32>.  The end pointer is recomputed
// on every iteration from the vector's count and array members, which is what the original
// code does and is kept -- hoisting it would be a different program if the body could resize.
//---------------------------------------------------------------------------------------------


#endif
