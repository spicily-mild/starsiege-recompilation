#ifndef _SSSHAPEHOLDER_H_
#define _SSSHAPEHOLDER_H_
#include <ssDamageDecl.h>

//
// ssShapeHolder -- the pair of Herc members holding the resource handle and the shape instance, and what it takes to fill them.
//
// loadHercShape stores a resource handle, then the shape instance built over it:
//
//
// SO the first is a resource handle and the second is a shape instance built over it.  Both are one dword.
// The order is load-then-unlock, which is what makes reloading a shape a Herc already has hit the
// resource cache instead of dropping the last reference and reading it off disk again.
//
// ---------------------------------------------------------------------------------------------
// Two independent facts say the handle is the same kind of object this tree calls ResourceObject,
// and neither was arranged to match the other:
//
//   * the original code.  The unlock fetches the
//     handle's owning manager from the handle and passes it as the unlock's first argument.
//   * THIS TREE'S header.  inc/resManager.h lays ResourceObject out as five link pointers (0x14),
//     resource, lockedData, flags, volume, path, name,
//     filePath, fileName, fileOffset, fileSize, type, **rm**,
//     lockCount.  `ResourceManager *rm` falls at the same place, and Resource<T>::unlock()
//     is literally `obj->rm->unlock( obj, ms )`.
//
// A code-derived offset out of Starsiege.exe and a declaration out of a different engine's source
// landing on the same byte is corroboration, not a coincidence -- the two TS resource layers are
// the same lineage at that field.  It is also why `Resource<T>` (inc/resManager.h:135) can occupy
// the original dword: it holds ONE member, `ResourceObject *obj`, so sizeof is 4.
//
// ---------------------------------------------------------------------------------------------
// The shape instance must use its original derived layout.
//
// The original object is 0x1bc bytes: a 0x108-byte TS::ShapeInstance base followed by
// three TS::MaterialLists, a plugin-child Vector and detail
// fields through the end of the object (decompile).  Weapon shapes further derive a 0x1f0-byte
// ESPluginInstance with a TMat3F (inline construction).  These are now represented by
// ESShapeInstance and ESPluginInstance in ssShapeInstance.h.  Their
// constructors, sizes, and material/detail fields are typed and pinned there; the weapon release
// also uses their virtual destructor.
//
// Correction r109: the prior warning said original sequences started at another offset than this tree's
// vector, a 12-byte layout difference.  Original Shape RTTI instead places the 16-byte
// Vector<Sequence>; SetSequence reads its data pointer.  The source agrees.
// This settles those two offsets only; it does not establish the entire older engine layout.
//
//      Only represented ES-derived fields may be read at their original offsets. 
//
// ci -- narrowed, measured. The older warning was already narrowed for the three fields the hit path
// reads: this tree's TS::ShapeInstance puts fpShape, fRootDeltaTransform and the
// fTransformList data pointer, and TS::Shape puts fRadius, fCenter and the
// fObjects data pointer -- all at the original offsets (ts_shapeInst.h "Original layout").
// ssAreaDetach.cpp's two shape reads and SSMount::getWorldTransform's two are therefore
// literal. The sequence Vector is NOT at the original offset.
//
// The earlier conclusion that OffShapePtr (0x70), OffRootDelta (0xa0) and the sequence data pointer
// (0x48) were necessarily wrong against these instances is superseded by these measured offsets.
// Use the typed accessors below: each identifies its owner and operation without assuming that
// another same-named engine class has the same complete layout.
//
// What is faithful, then, and what remains open:
//   faithful   vehicle and weapon instance sizes/tails, the three ES MaterialLists, plugin-child
//              Vector, detail sentinels, weapon transform, typed constructor/destructor lifecycle,
//              load-before-unlock order, and the underlying shape data (cy_JUDG.dts reports the
//              same 104 nodes in the same order as the running original; tools/m4_gate.py match).
//   open       plugin-object attachment remains incomplete.  The measured plugin vtable has two
//              slots: deleting destructor and plugin RenderItem::render, now
//              represented by ESPluginInstance::render.  Damage/material paths read the
//              typed fields directly and do not dispatch through that render slot.
#include <types.h>
#include <ts_shapeInst.h>

class ESDamage;

// Load, release-the-previous, and build, in original order.
//
//   handleSlot   &herc[0x590], read and written as a Resource<TS::Shape>
//   holderSlot   &herc[0x594], written with the new TS::ShapeInstance * (or 0)
//   shapeFile    the name, extension and all
//
// Returns true when BOTH slots ended up populated.  A load that succeeds but whose shape cannot
// support an instance leaves the handle set and the holder null, which is a state the original
// routine cannot reach -- see ssShapeHolderCanInstance below for why this file refuses there.

// The same, against the ResourceManager the caller fetched (the Flyer's loader looks it up through its own manager's object 2,
// and tests that lookup for null before it reads the manager out of it).  ssShapeHolderLoad passes cg.resManager.
class ResourceManager;

// Drop both, in the reverse order: delete the instance first, then unlock the handle.  The original
// routine has no teardown of its own -- it only ever replaces -- so this has no VA and exists
// because the rebuild's Herc must be destructible.

// The four conditions this file refuses on, none of which the original routine tests.  Stated as a
// predicate rather than buried in the loader so that the divergence is one named thing:
//
//   1. no ResourceManager                 -- cg.resManager is null on a bring-up with no volumes
//   2. the resource did not resolve       -- load() answered null, or answered with no payload
//   3. the shape has no nodes             -- TS::ShapeInstance::init() indexes fNodes[0] blind
//   4. the shape has no material list     -- the ctor does `fpMaterialList->load(rm,1)` unguarded
//
// 3 and 4 are faults in this tree's constructor, not merely odd inputs, which is why they are
// tested before the allocation rather than after it.  The original ctor is a different function and
// may well tolerate them; that is unread, and guessing either way would be inventing behaviour.

//---------------------------------------------------------------------------------------------
// The accessors that replace the original offset arithmetic.
//
// Each names the original expression it stands in for, so a reader can check that the datum is the
// same even though the address it is fetched from is not.
//---------------------------------------------------------------------------------------------


// repaints the selected entry in the ESShapeInstance MaterialList.
// The list and its material payload are carried by the existing typed engine classes.

// derived Damage's node-material callback, using the typed ES instance at pair+4.
// (now ESDamage::applyNodeMaterialOverride, an ESDamage virtual; ssDamageCtor.h)

// commitDetailLevelAndUpdate on the herc's shape instance: latches fDetailLevel into the ES
// instance's detail member and brings the node transforms current (ShapeInstance::animate).  The holder must be a
// loaded one: ssShapeHolderLoad allocates the 0x1bc-byte ESShapeInstance this writes into.
#endif
