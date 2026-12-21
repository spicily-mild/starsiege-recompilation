#ifndef _SSMOUNTNODE_H_
#define _SSMOUNTNODE_H_

#include <sim.h>

struct HardPointDefinition;       // inc/ssVehicleDefClasses.h: actual descriptor row

//
// resolveMountNodeName -- binding a mount to its descriptor and giving it the
// shape-node name it will hang from.
//
//      Mount     descriptor   pointer to the hard-point definition row
//      HardPoint nodeName     node-name string; empty selects the default shape node
//
// and this function stores its second argument in the Mount's descriptor member and tests strlen of that argument's node name.
// The earlier partial SSMountDef view was wrong: the producer passes an HardPointDefinition row,
// whose sizeClass, nodeName, restAngleKind, and positionOffset are shared with typed readers.
//
// The default is "head0".  When the descriptor carries no name, the original code copies exactly six
// bytes -- `movs dword; movs word` -- which is "head0\0".  Not an empty string,
// not a null: a real shape-node name that the mount will genuinely attach to.  A reimplementation
// that left the name empty here would produce a mount that silently attaches to nothing, and the
// nearest symptom would be geometry in the wrong place several subsystems away.
//
// The name is copied, not pointed at.  Both paths write into the Mount's own inline buffer at its start
// with an inline strcpy, so the Mount owns its name and the descriptor's storage may go away.
// SS_MOUNT_NODE_NAME_MAX below is the space available before the descriptor pointer, and the original code does NOT
// bound the copy -- a descriptor name of 36 characters or more overruns into the descriptor
// pointer.  That is the original's behaviour, not a safety margin it observes.
//

//
// The maximum was derived as "from the buffer start up to the next field I know about", which was the descriptor
// pointer.  getMountWorldTransform reads nodeIndex as an index and
// multiplies it by 52 to select a node transform, so nodeIndex lives between the name and the descriptor pointer and the name cannot
// reach it.  A bound taken from the nearest known neighbour is only ever an upper bound, and this
// is the second time in this project that reading one more function moved one in.
// HardPointDefinition::restAngleKind: the way the mounted weapon faces at rest (the hard-point row's third letter in
// newHardPoint; its letter I stores 4, which has no name here).
enum SSMountRestAngle { RestForward = 0, RestBackward = 1, RestLeft = 2, RestRight = 3 };

#define SS_MOUNT_NODE_NAME_MAX      0x20
#define SS_MOUNT_DEFAULT_NODE_NAME  "head0"     // six bytes including the NUL

class Weapon;
class ESShapeInstance;
class SSMount
{
public:
   char        nodeName[SS_MOUNT_NODE_NAME_MAX];   // inline, owned
   Int32       nodeIndex;                          // selects a 52-byte node transform
   const HardPointDefinition *descriptor;        // the row passed by buildWeaponSlotsFromInventory

   // Three TMat3F IN A ROW, and the spacing is what confirms them: 0x2c -> 0x60 -> 0x94 is exactly
   // 0x34 apart twice, and 0x34 is sizeof(TMat3F) (RMat3F's Int32 flags + float m[3][3] = 40, plus
   // Point3F p = 12).  The same 52 appears independently as the node-array stride the disassembly
   // computes with its lea/lea/shl idiom.  Layout that self-validates like this is worth more than
   // any single reading of it.
   UInt8       dirty;                              // set when the cached world is stale
   TMat3F      preTransform;
   TMat3F      postTransform;
   TMat3F      world;                              // the cached result
   Weapon     *shippedWeapon;                       // mounted weapon, or null for an empty slot.
                                                   //        ("a pointer, not padding"; a live read found 0x0dba7018 in it)
                                                   //        until the record's reader was identified:
                                                   //        WeaponMountRecord's weapon pointer (certain) and ssMountRecordItem's
                                                   //        read of that pointer -- the sums' stride walk -- read it
                                                   //        as the weapon; ssVehicleTick.cpp's two sites do too.
   ESShapeInstance *shape;             // the shape instance whose node the mount is bound to
   void advanceBoundAnimation();
   void resolveNodeName( const HardPointDefinition *def );
   void updateTransformAndAnimation(const EulerF *angles, const TMat3F *transform, bool force);
   TMat3F * getWorldTransform();
   EulerF getMountRestAngles();
};

// SSMount::resolveNodeName.  Returns nothing: the strcpy result is left in the return register.
//
// Order matters and is preserved: the descriptor is stored first, unconditionally, and only then
// is the name resolved.  A mount whose descriptor has an empty name still ends up bound.

// The mount's world transform, composed and cached.


//---------------------------------------------------------------------------------------------
// --- the aiming decision inside computeMuzzlePointAndDirection ---
//
// This is step 5 of the fire chain and it consumes SSMount::getWorldTransform's output directly.
// The function is 824 bytes, and MOST of it is not a Starsiege rule: the tail transposes the 3x3
// in place and negates p, which is TMat3F::inverse() for an orthonormal matrix, and the branch
// above it -- taken when the matrix carries RMat3F::Matrix_HasScale -- is the adjoint form of the
// same thing.  The original code has both inlined.  This tree has TMat3F::inverse(), so that half
// binds to the tree's primitive rather than being transcribed, exactly as SSMount::getWorldTransform
// binds to the tree's real TMat3F.
//
// The original layout and the tree'S RMat3F agree exactly, which is what licenses that binding:
//
//     flags        the code tests bit 0x4, and the tree names it Matrix_HasScale
//     m[3][3]      nine floats, copied with a `rep movsd` of exactly 9
//     p            three floats, read separately
//
// The nine-dword copy from the start of the matrix is the measurement: a 3x4 or 4x3 layout would have copied twelve.
//
// What is left is the decision, and it is a real branch:
//
//     if( target )   dir = normalize( *target - mount.p )
//     else           dir = row 1 of mount.m
//
// A supplied target point aims AT it from the mount's own position; with no target the muzzle
// direction is the mount's second row, which is Darkstar's +Y forward axis.  That is the difference
// between a tracking shot and a straight one, decided here rather than in the projectile.
//
// The divisor is 1.0f and was read, not assumed.  The load of the pool constant fetches the four bytes
// 00 00 80 3f, and the code computes 1.0f/len once and multiplies the three components by it rather
// than dividing three times.  So it is an ordinary normalize, not a scale to some weapon-specific
// range -- which is what any other constant would have meant.
//
// A ZERO-length separation is not guarded in the original code: firing at a target exactly at the
// muzzle divides by zero and yields infinities.  This returns false in that case and leaves `out`
// untouched, and says so rather than claiming the original does likewise.
//
// The third row of the transform on the weapon's mount is read at entry into a local this decision
// does not consume; it belongs to the matrix half and is not modelled here.
//
// `target` may be null, which is the else arm.  Returns false only for the degenerate separation.

#endif
