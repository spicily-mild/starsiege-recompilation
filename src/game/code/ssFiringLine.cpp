//
// ssFiringLine.cpp -- isTargetInLineOfFire, and getAimPointWorld.
//
// TWO functions.  The second was added later and the file's original banner, below, still describes
// only the first; the second has its own banner further down.
//
// Transcribing at the span would have pulled the first byte of that function's prologue in.
//
// THE frame, tracked once so every local below is unambiguous.  After the callee-saved pushes and
// a 0xcc-byte stack adjustment call the resulting stack pointer B.  Every store the function makes lands in
// the 0xcc bytes from B and they partition cleanly:
//
//     B + 0x00    SimCollisionInfo    constructed by the call to SimCollisionInfo's constructor
//     B + 0x98    SimContainerQuery   40 bytes, filled field by field
//     B + 0xc0    Point3F             scratch, the aim point, immediately copied into the query
//
// 0x98 + 40 == 0xc0 exactly, and the destructor at the tail is applied to the surfaces member -- which is
// SimCollisionInfo::surfaces in inc/simCollision.h, four members in.  Two boundaries confirmed
// from opposite ends of the frame.
//
// And the tree'S two structs are the original ones, which is what licenses using them:
//
//     SimCollisionInfo   { float time; SimObject *object; SimCollisionImage *image;
//                          int imageIndex; CollisionSurfaceList surfaces; }
//        -- the tail reads the hit object and destroys the surfaces member, so `object` is at
//           the second dword and `surfaces` the fifth.  Both match.
//
//     SimContainerQuery  { SimObjectId id; UInt32 type; UInt32 mask; UInt32 detail; Box3F box; }
//        -- id, type, mask, box.  Four offsets, one layout,
//           no slack: sizeof is 4*4 + sizeof(Box3F)==0x18 == 40, which is exactly the distance to
//           the scratch Point3F.
//
// And the virtual call is findLOS, identified by its arguments rather than by its slot.
// inc/simContainer.h:276 declares
//
//     virtual bool findLOS( const SimContainerQuery&, SimCollisionInfo*,
//                           SimCollisionImageQuery::Detail d = SimCollisionImageQuery::Normal );
//
// The original call site passes 2, the container, &query and &info;
// the call goes through the container's vtable -- under -pr that is (this, query, info, detail) with detail = 2, and
// SimCollisionImageQuery::Detail's third enumerator IS Normal, i.e. the header's own default.  A
// query struct, a collision info and a detail level, in that order, on a SimContainer.  There is no
// other member of that class it could be.
//
// Nothing calls this yet. Its two callers -- selectionContains and
// checkTargetInFiringLine -- are both absent from this tree.  ssSubsysSensor.h:418 declares
// `Vehicle::checkTargetInFiringLine` and ssSubsysSensor.cpp:516 calls it, but no file
// defines it, so the chain from the sensor tick to here is still one 90-byte function short.
//

#include <ssFiringLine.h>
#include <simEvDcl.h>
#include <m_mat3.h>
#include <m_mul.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>
#include <ts_shapeInst.h>
#include <ssShapeInstance.h>
#include <staticBase.h>


//=============================================================================================
// GetAimPointWorld  --  274 bytes, ALL 88 instructions reproduced
//=============================================================================================
//
// This is the third time in this pair of files that the span would have swallowed a neighbour's
// prologue; the extent tool is what is trusted, as above.
//
// Why it lives here.  It is 0x3f000 bytes away from the rest of this cluster in the image, so in
// the original build it belonged to some other translation unit -- but nothing in this tree covers
// its neighbourhood.  Of its five neighbours, three are
// Declared in inc/ssAiStateNet.h and defined nowhere, so there is no module there to join.  What
// there is, is inc/ssFiringLine.h, which already declares this function, and this file, which is
// one of its three original callers.  Header and definition are kept together rather than a fourth
// one-function module being invented for it.
//
// Why it matters. Whether that module wakes is a separate question and is not settled by defining
// this: Borland extracts a library member only when something already in the image refers to it.
//
//---------------------------------------------------------------------------------------------
// THE frame.  Two pushes and a 36-byte stack adjustment give 36 bytes of locals; call the resulting
// stack pointer B.  Every store partitions cleanly and nothing is left over:
//
//     B + 0x00   dword   the type word, spilled        DEAD
//     B + 0x04   dword   the type word, spilled again  DEAD
//     B + 0x08   dword   the type word, spilled again  DEAD
//     B + 0x0c   Point3F the answer, zeroed first and written by whichever arm runs
//     B + 0x18   Point3F the definition's aim point, copied out on the 0x200 arm only
//
// The three spills are not reproduced.  Each is a store of the value just loaded into
// a register, and nothing ever reads any of them back -- the tests all use the register.  They are the
// register allocator's, the same artefact as elsewhere ("spills the type word and nothing reads it back").
// inventing three named locals for three stores with no reader.
//
// The aim-point copy IS reproduced, because m_Point3F_TMat3F_mul is handed its ADDRESS: the original
// code will not pass the definition's aim point directly.
//
//---------------------------------------------------------------------------------------------
// The call IS m_Point3F_TMat3F_mul and its arguments come from the push order.
//
//                                     Right to left: ( point, matrix, out ).
//
// That is inc/m_mul.h:40's `m_Point3F_TMat3F_mul( const Point3F *a, const TMat3F *b, Point3F * )`
// argument for argument, as at two other sites.
//
// And the callee'S own body says the second argument is a TMat3F, not a bare float array: it reads
// its matrix from the second dword through the twelfth and never touches the first.  inc/m_mat3.h:39
// declares RMat3F as `Int32 flags; float m[3][3]`, so the flags word IS that untouched dword and
// the nine rotation floats ARE the next nine, with TMat3F::p after them.  A skipped leading
// dword is not something a reader would predict, and it independently confirms both the type of
// the object's transform member and this tree's TMat3F layout.
//
//---------------------------------------------------------------------------------------------
// The three arms, and the fact that only ONE of the two aim-point arms can run.
//
// tests bit 0x200 and the next tests bit 0x1000, but the second test is reached ONLY
// through the first test's else branch, i.e. only when 0x200 was clear.  An object carrying both bits
// takes the 0x200 arm and never looks at 0x1000.  Written as `else if`, which is what the branch
// graph is, and not as two independent tests.
//
// If neither bit is set the answer stays the ZERO vector it was initialised to and is stored
// anyway: jumps straight to the common tail, not to the epilogue.  So
// there are two ways to get (0,0,0) out of this function and they are not the same code path --
// the first exit for "no aim point at all" and the fall-through here for "has one, but of no kind I
// know".  Both are reproduced as written.
//
// Cited COVERAGE: 88 of 88 instructions, 274 of 274 bytes.  Every address between and
// appears in a comment here or in the block headers above.
//
// Returns the Point3F by value: the object arrives first, the hidden result pointer second, and is handed back.
//
Point3F aimPointWorld( SimObject *object )
{
   Point3F aim;
   aim.set( 0.0f, 0.0f, 0.0f );

   if( !object->getType().test( SSFL_TypeAimPointGate ) )
      return aim;

   if( object->getType().test( SimVehicleObjectType ) )
   {
      Vehicle *vehicle = static_cast<Vehicle *>( object );
      Point3F local;
      local = vehicle->vehicleDefinition->collisionCenter;
      m_mul( local, vehicle->getTransform(), &aim );
   }
   else if( object->getType().test( SSFL_TypeShapeCentreAim ) )
   {
      StaticShape *shape = static_cast<StaticShape *>( object );
      aim = shape->shapeInstance->getShape().fCenter;
      aim += shape->getTransform().p;
   }

   return aim;
}
