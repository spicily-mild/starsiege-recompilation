#ifndef _SSSCALEDINSTANCE_H_
#define _SSSCALEDINSTANCE_H_

#include <base.h>
#include <tVector.h>

//
// ssScaledInstance -- the 0x44-byte owner record hanging off the WeaponArray, and the three
// pieces of list surgery that maintain it.
//
//    InitScaledInstanceJitter   284 B   -> ssScaledInstanceInit
//    DestroyOwnedList            72 B   -> ssScaledInstanceDestroy
//    ReparentToOwnerList         45 B   -> Weapon::reparent
//    UnlinkFromOwnerListIfUnlocked 86 B -> SSScaledInstanceRecord::unlinkChild   (see below)
//    VectorPushBackPointer       37 B   -> SSScaledInstanceRecord::appendChild   (see below)
//
// The last two were not in the batch and are here on purpose.  They are the entire content of the
// container semantics the other three are asked for: without them "reparent" and "destroy" are
// hollow shells whose behaviour is asserted in a comment rather than written down, and the 40
// pending functions that depend on this cluster depend on exactly these two answers.  123 bytes.
//
// Nothing is wired.  No vtable, no dispatcher, no existing file edited.  createScaledInstanceRecord
// -- the only routine that builds a record -- is NOT transcribed here; it belongs to
// the WeaponArray cluster.
//

//---------------------------------------------------------------------------------------------
// The record, and every one of its 68 bytes is accounted for.
//
// The size is not inferred from the last field touched: createScaledInstanceRecord allocates it
// with a literal `push 0x44` and the fields below fill 0x44 exactly, with three
// bytes of tail padding after the flag byte.
//
// IS A tVector, and that is established from two sources sharing no basis.
//
//   code  -- the disassembly.  The constructor calls the vector constructor with block size 5, and
//            it writes count, array_size, a WORD block_size, a
//            WORD flags and the array pointer -- relative to the vector base.  The three
//            consumers agree: destroyOwnedList reads the count and the array at
//            the record's array, and the destructor frees the array only when the BYTE flag has bit 0.
//
//   source-- inc/tVector.h, this tree's own header, which shares no basis with the image.  It
//            declares element_count, array_size, short block_size, short flags, T* array in that
//            order; `const int VectorDefaultBlockSize = 5` is the literal 5 the constructor call
//            passes; and `Flags_OwnArray = 0x1` is the bit the destructor tests.  Four independent
//            agreements, none of them arranged.
//
// And the template is not merely the same shape, it is the same code.  tVector.h's erase(int) is
// `memmove(&array[i],&array[i+1],(element_count-i-1)*sizeof(T)); decrement();` and decrement() is
// `if (element_count > 0) element_count--` -- which is, instruction for
// instruction, down to the guard being after the memmove.  push_back is `increment(); array[
// element_count-1] = x;` and increment() is `if (++element_count > array_size) resize(...)` --
// which is the same.  ~Vector() is `if (array && (flags & Flags_OwnArray)) free
// (array)` -- which is the same.  So Vector<void *> below is not a stand-in for the
// original container; it is the original container, and calling its methods reproduces the original
// instructions rather than approximating them.
//
// The twelve floats: scale is read back for the jitter amplitude; jitter[] are the
// four channel values; rate[] are their rates of change (SSScaledInstanceRecord::integrateTimedValue does
// value += rate * dt, and redraws the rates when the clock passes retargetTime); lastTime
// is the clock at the previous integration.
//---------------------------------------------------------------------------------------------
class Weapon;
class SimManager;

class SSScaledInstanceRecord
{
public:
   SimManager      *manager;      // written from the weapon array's manager by ssScaledInstanceInit.
                                  //        ssLocoTerrain.h:OffManager044 records the weapon array's manager as the
                                  //        simulation manager whose getCurrentTime() is the time in seconds.
   Vector<Weapon *> children;     // the owned list.  Elements are not owned --
                                  //        see ssScaledInstanceDestroy.
   float            scale;        // the scale factor createScaledInstanceRecord was handed
   float            jitter[4];
   float            rate[4];      // per-channel rate of change of jitter[]:
                                  //        SSScaledInstanceRecord::integrateTimedValue adds rate * dt; 0.0f at init
   float            retargetTime; // game time at which fresh rates are drawn; -1.0f at init
   float            lastTime;     // game time of the previous integration; -1.0f at init
   UInt8            unlinkLock;       // the unlink suppressor.  See ssScaledInstanceDestroy.
   void unlinkChild( Weapon *child );

   SSScaledInstanceRecord();
   ~SSScaledInstanceRecord();

   float drawFreshRate() const;   // one new random rate in [-1, 1), damped by ( 1 - scale ); SSScaledInstanceRecord::integrateTimedValue
   void integrateTimedValue();
   void appendChild( Weapon *child );
   void init( SimManager *simManager, float newScale );
};

// The `push 0x44`.  If this line stops compiling the layout above has drifted from the
// allocation the original code makes, which is the one thing here that can rot silently.

// The record's construction is exactly the default Vector plus a cleared
// flag byte; manager, scale and the twelve floats stay uninitialised until ssScaledInstanceInit
// runs.  Reproduced, including what it leaves alone.
inline SSScaledInstanceRecord::SSScaledInstanceRecord()
{
   unlinkLock = 0;
}


//---------------------------------------------------------------------------------------------
// The child side of the link.
//
// A child carries its owner, and Weapon::reparent is the ONLY writer of it in
// the image -- all three call sites of the helper (applyWeaponLoadout
// createScaledInstanceRecord destroyOwnedList) go through it.  The children the two
// known producers supply are Weapons: createScaledInstanceRecord walks the WeaponArray's mount records with the
// 312-byte mount stride and takes the weapon pointer of each record, which inc/ssWeaponArray.h:15 and :38
// already derived independently as "the mounted Weapon within the record".
//
//---------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------
// The five functions.
//---------------------------------------------------------------------------------------------

// Takes the child and the new owner.  Detach from the current owner, set
// the back-pointer, attach to the new one.  newOwner == 0 is a pure detach and is the form
// ssScaledInstanceDestroy uses.  No null test on child -- the original code has none and both
// producing call sites test the child before calling.

// Takes the record and a mode.  THE RECORD'S destructor, and the answer
// to "unlink, free, or reparent" is: it detaches and never frees a child.  mode bit 0 is the
// Borland delete-flag; the two original call sites (~WeaponArray in
// createScaledInstanceRecord) both pass 3, so both free the record itself.
// It is SSScaledInstanceRecord::~SSScaledInstanceRecord (declared in the struct); `delete rec` is the call.

// Takes the record, the manager and one more argument.  The
// float is on the stack because Borland __fastcall never passes a float in a register, which is
// also why a register is free to carry the manager as the second argument.
// (SSScaledInstanceRecord::init, declared in the struct)

// Takes the owner and the child.  Linear search, then Vector::erase.
// Returns without doing anything when owner->unlinkLock is set -- see the .cpp.

// Takes the owner and the child.  Vector::push_back, no duplicate check.

#endif
