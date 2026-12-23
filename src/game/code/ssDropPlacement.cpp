//
// ssDropPlacement.cpp -- the Tank's turn-rate band, and the no-op its caller makes.
//
// Both belong to Tank::computeDropPlacement (below), the server's per-tick movement advance, reached from
// maybeUpdateLocomotionAnimation <- Tank::advanceObjectTick <- Tank::tickAt30Hz.
//

#include <base.h>
#include <ssAngles.h>
#include <ssControlAxisQueries.h> // the module's header statics, in the original order
#include <ssSubsystemQueries.h>
#include <ssSensorQueries.h>
#include <ssRunTimer.h>
#include <ml.h>
#include <math.h>

#include <ssDropPlacement.h>
#include <simMovement.h>
#include <ssLocoTerrain.h>
#include <m_dot.h>
#include <m_mul.h>
#include <tank.h>
#include <ssVehicleDefClasses.h>
#include <ssShapeInstance.h>


// The three thresholds, as pushed immediates passed to cos, in pairs.
//
// They are angles in radians and the field they are compared with is a cosine, which is why every
// one of them goes through cos() at run time and none of them is folded.  Degrees are given
// because they are what makes the band structure legible; the code never sees them.
#define SS_TK_NARROW_ANGLE  SS_DEGREES( 25.0 )   /* 25 degrees: pushed as the double 0x3fdbecde60000000 */
#define SS_TK_MID_ANGLE     SS_DEGREES( 35.0 )   /* 35 degrees: 0x3fe38c3540000000 */
#define SS_TK_WIDE_ANGLE    SS_DEGREES( 40.0 )    /* 40 degrees: 0x3fe6571840000000 */


//---------------------------------------------------------------------------------------------
// one contact between the Tank's collision box and a plane (unit `normal`, `planeDist` along it), the box carried by
// `transform`.  A box is touching the plane when the distance of its centre (the collision sphere's centre, carried by the transform)
// from the plane is no more than the sphere's radius AND no more than the box's extent along the normal -- the sum of the half extents
// times |axis . normal| over the transform's three axes.  The depth is that extent less the centre distance; a negative depth is no
// contact.  A contact marks the movement (`contact`).  A body at rest (AtRest) takes no impulse: it zeroes its two velocities, puts
// the transform back to its own and answers true.  Otherwise the supporting corner (each half extent signed against its axis's dot
// with the normal) is collided, its velocity taken, the part along the normal removed, and what is left -- the sliding part -- applied
// back as an impulse scaled by friction * mass; a positive depth then pushes the body, and the caller's transform with it, out along the
// normal.
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0042ee88 Tank::resolvePlaneContact
bool Tank::resolvePlaneContact( TMat3F *transform, Point3F *normal, float planeDist )
{
   float penetration;
   float centreDist;
   Point3F centre;
   m_mul( collisionImage.sphereImage->center, *transform, &centre );
   centreDist = fabs( planeDist - m_dot( *normal, centre ) );
   if( centreDist > collisionImage.sphereImage->radius )
      return false;

   Point3F axisX;
   axisX.x = transform->m[ 0 ][ 0 ];
   axisX.y = transform->m[ 0 ][ 1 ];
   axisX.z = transform->m[ 0 ][ 2 ];
   Point3F axisY;
   axisY.x = transform->m[ 1 ][ 0 ];
   axisY.y = transform->m[ 1 ][ 1 ];
   axisY.z = transform->m[ 1 ][ 2 ];
   Point3F axisZ;
   axisZ.x = transform->m[ 2 ][ 0 ];
   axisZ.y = transform->m[ 2 ][ 1 ];
   axisZ.z = transform->m[ 2 ][ 2 ];
   Point3F half;
   computeContactHalfExtents( &half );
   penetration = fabs( m_dot( *normal, axisX ) * half.x )
                       + fabs( m_dot( *normal, axisY ) * half.y )
                       + fabs( m_dot( *normal, axisZ ) * half.z )
                       - centreDist;
   if( penetration < 0.0f )
      return false;

   contact = true;
   if( movementFlags.test( AtRest ) )
   {
      lVelocity.set( 0.0f, 0.0f, 0.0f );
      aVelocity.set( 0.0f, 0.0f, 0.0f );
      *transform = this->transform;
      return true;
   }

   CollisionSurfaceList unusedSurfaces;                                               // built and destroyed, never used
   Point3F support;
   if( m_dot( axisX, *normal ) < 0.0f )
      support.x = half.x;
   else
      support.x = -half.x;
   if( m_dot( axisY, *normal ) < 0.0f )
      support.y = half.y;
   else
      support.y = -half.y;
   if( m_dot( axisZ, *normal ) < 0.0f )
      support.z = half.z;
   else
      support.z = -half.z;
   Point3F world;
   m_mul( support, *transform, &world );
   collide( world, *normal );
   world -= transform->p;
   Point3F velocity;
   getVelocity( world, &velocity );
   float alongNormal = m_dot( velocity, *normal );
   velocity.x -= alongNormal * normal->x;
   velocity.y -= alongNormal * normal->y;
   velocity.z -= alongNormal * normal->z;
   float slide = -coefficient.friction * coefficient.mass;
   velocity.x = slide * velocity.x;
   velocity.y = slide * velocity.y;
   velocity.z = slide * velocity.z;
   applyImpulse( world, velocity );

   if( penetration > 0.0f )
   {
      Point3F push = *normal;
      push *= penetration;
      lPosition += push;
      transform->p += push;
   }
   return true;
}

// Tank::dropPlacementValid, which loads true and returns.  Nothing in the image refers to it (no call, no table):
// with the empty function after it, what a debug build's checks leave in a release unit.  The name is ours.
//@ 0x0042f2a8
bool Tank::dropPlacementValid()
{
   return true;
}

//---------------------------------------------------------------------------------------------
// Tank::onTransformPublished, ONE byte: a bare `ret`.  It is not a stub for something with a result: its sole
// caller does not use the return value (the next instruction overwrites the result register, and nothing is pending on the x87
// stack), and it is not in a vtable.  The bytes that follow it in the image are a second, live virtual
// override (Tank::processCollision, below), so the span must not be taken for "twelve bytes of nothing".
//
// It is transcribed so that the call site in ssTkComputeDropPlacement can be written as the call the image
// makes.  Under this tree's build flags (-pr, -k-) an empty __fastcall body compiles to exactly one `ret`.
// What the original source had here cannot be recovered -- an empty virtual, a stripped assertion, a hook --
// and none of those guesses is written down.
//@WRITTEN 0x0042f2ac Tank::onTransformPublished
void Tank::onTransformPublished()
{
   //
   // The parameter is typed from the CALL SITE and from nothing else: the caller sets a register to the
   // receiver before calling.  The callee reads no register, so its own body can never confirm a
   // signature, and claiming more than "one fastcall register argument" would be invention.
}


//=================================================================================================
// Tank::processCollision: the six-byte `call ; ret` that forwards to processCollisionImpacts.
//=================================================================================================
//@WRITTEN 0x0042f2b0 Tank::processCollision
bool Tank::processCollision( SimMovement::MovementInfo *info )
{
   return processCollisionImpacts( info );
}

//---------------------------------------------------------------------------------------------
// resolve the contacts of a collision result against every surface that faces the Tank (distance not negative): the
// surface's normal and point are carried into the world by the group's transform, and the plane is handed to resolvePlaneContact with
// the movement's transform.  The normal of a surface that did resolve is kept as the ground normal -- the first one, then any whose
// z is larger.  Nothing in the image calls it.
//---------------------------------------------------------------------------------------------
//@ 0x0042f2b8
bool Tank::resolveContactsAgainstSurfaces( SimMovement::MovementInfo *info )
{
   bool resolved = false;
   for( Int32 i = 0; i < info->collisionList.size(); i++ )
   {
      SimCollisionInfo &collision = info->collisionList[ i ];
      CollisionSurfaceList &surfaces = collision.surfaces;
      for( Int32 j = 0; j < surfaces.size(); j++ )
      {
         CollisionSurface *surface = &surfaces[ j ];
         if( surface->distance >= 0.0f )
         {
            Point3F normal;
            m_mul( surface->normal, static_cast<const RMat3F &>( surfaces.tWorld ), &normal );
            Point3F point;
            m_mul( surface->position, surfaces.tWorld, &point );
            if( resolvePlaneContact( info->transform, &normal, m_dot( normal, point ) ) )
            {
               if( resolved )
               {
                  if( normal.z > groundNormal.z )
                     groundNormal = normal;
               }
               else
                  groundNormal = normal;
               resolved = true;
            }
         }
      }
   }
   return false;
}

//---------------------------------------------------------------------------------------------
// the half extents of the Tank's collision box, from the first object of the root node of its shape instance, each
// halved and no less than 0.5.
//---------------------------------------------------------------------------------------------
//@ 0x0042f3fc
Point3F *Tank::computeContactHalfExtents( Point3F *out )
{
   Box3F box;
   TS::ObjectInstance *object = modelInstance()->getNode( 0 )->fObjectList[ 0 ];
   object->getBox( modelInstance(), box );
   Point3F half;
   half = box.fMax;
   half -= box.fMin;
   half *= 0.5f;
   if( half.x < 0.5f )
      half.x = 0.5f;
   if( half.y < 0.5f )
      half.y = 0.5f;
   if( half.z < 0.5f )
      half.z = 0.5f;
   out->x = half.x;
   out->y = half.y;
   out->z = half.z;
   return out;
}

//---------------------------------------------------------------------------------------------
// Tank::selectTurnRateBandForAngle.
//
// __fastcall( the vehicle in a register ).  Returns a float in ST0.
//
// What it is.  The vehicle's base speed, reduced by two independent penalties: how far
// off its desired heading it is pointed, and how sharp the turn it is being asked for is.  The
// second is quantised into four bands by the cosine (the ground normal's z).  It does not select
// a turn RATE, it selects a multiplier and then answers a speed.
//
// THE bands, and note they join up:
//
//      angle < 25 deg          band = 1.0                       (no penalty at all)
//      25 .. 35 deg            band ramps 1.0 -> 0.5
//      35 .. 40 deg            band ramps 0.5 -> 0.0
//      angle >= 40 deg         band = 0.0, and the friction coefficient is zeroed
//      35 deg or wider, with a flag bit set:  band = 0.3 flat, both ramps skipped
//
// The two ramps meet at exactly 0.5 at 35 degrees, from two differently-shaped expressions -- the
// first adds 1.0 then halves, the second halves the numerator before dividing.  That continuity
// was not designed into this transcription; it fell out of it, and it is the cheapest available
// check that neither expression was mis-read.
//
// The float comparisons are Borland's, and three of them are written inside-out on purpose.
// A comparison with a NaN operand goes the other way from what a plain `<` would give.
//   * The first test skips the whole band selection on an unordered compare, which is plain `>`.
//   * The two ramp tests skip a ramp only on an ordered compare that succeeds, so a NaN falls INTO the ramp.
//     Plain `<` would do the opposite, so these two are written
//     `!( a >= b )`.  That is not a stylistic choice and rewriting it as `<` is a behavioural
//     change dressed as a cleanup.
//   * The dot-product test picks zero on an unordered compare, which is plain `>`.
//
//@WRITTEN 0x0042f4e8 Tank::selectTurnRateBandForAngle
float Tank::selectTurnRateBandForAngle()
{
   // The cosine is read ONCE, into a stack slot, and every comparison
   // below uses that copy.
   const float cosAngle = groundNormal.z;

   // The scale is set to 2.0f before anything is decided, and only the widest band
   // takes it back down.  A caller reading coefficient.friction after this call sees 2.0f for every angle under
   // 40 degrees, including the 0.3f short-circuit.
   coefficient.friction = 2.0f;

   float band = 1.0f;

   if( cos( SS_TK_NARROW_ANGLE ) > cosAngle )
   {
      if( !( cos( SS_TK_MID_ANGLE ) >= cosAngle ) )
      {
         // The 25..35 ramp, 1.0 down to 0.5.
         //
         // Written in the original order of operands: a reversed subtract computes
         // cosAngle - cos(mid), not the reverse, and the divisor is
         // cos(narrow) - cos(mid).  cos() is called twice for `mid` here
         // (and that is the original instruction count); it is pure, so calling it
         // twice is redundant rather than meaningful, but nothing is folded away that the image
         // does not fold.
         band = (float) ( ( ( cosAngle - cos( SS_TK_MID_ANGLE ) )
                            / ( cos( SS_TK_NARROW_ANGLE ) - cos( SS_TK_MID_ANGLE ) ) + 1.0f ) * 0.5f );
      }

      // The original code launders the bit test through two bool conversions
      // pairs before branching, which is a compiler artefact of `bool b = (flags & 1); if (b)`
      // and carries no extra behaviour.
      else if( isLocallyOwned() )
      {
         // A FLAT 0.3 (0x3e99999a), and it takes precedence over BOTH remaining
         // bands -- a vehicle with this bit set never reaches the 35..40 ramp and never zeroes
         // coefficient.friction, however wide the angle.
         band = 0.3f;
      }

      else if( !( cos( SS_TK_WIDE_ANGLE ) >= cosAngle ) )
      {
         // The 35..40 ramp, 0.5 down to 0.0.
         //
         // THE 0.5 is on the numerator here, not applied to the finished quotient as it is in the
         // first ramp (where the multiply comes before the store to the temporary).
         // The two are algebraically the same and the instruction order is not; it is kept.
         band = (float) ( ( ( cosAngle - cos( SS_TK_WIDE_ANGLE ) ) * 0.5f )
                          / ( cos( SS_TK_MID_ANGLE ) - cos( SS_TK_WIDE_ANGLE ) ) );
      }
      else
      {
         // Both stores are integer zeros in the image, which is the same bit pattern as 0.0f.
         coefficient.friction = 0.0f;
         band = 0.0f;
      }
   }

   // The velocity, flattened.
   //
   // All three components are loaded from the velocity -- the z really is read -- and
   // then z is overwritten with zero before the normalise.  The load is dead and is
   // reproduced anyway, because "the original code reads this field" is a fact a later reader of
   // the field map needs and a deleted read cannot supply it.
   //
   // normalizef() is the original function, not an equivalent: inc/m_point.h defines
   // Point3F::normalizef() as `m_Point3F_normalizef(this)`, which is what
   // calls.  It uses the 0x5f400000 fast inverse-square-root approximation, so
   // dividing by sqrtf() here would give a different number.
   Point3F fwd = lVelocity;
   fwd.z = 0.0f;
   fwd.normalizef();

   // The desired heading, and the asymmetry with the block above is
   // real: only TWO dwords are read from the vehicle here, and the
   // third component is written zero with no load before it.  So whatever lives at
   // that slot is NOT the z of this vector -- it is the cosine read at the top.
   Point3F want;
   want.set( groundNormal.x, groundNormal.y, 0.0f );
   want.normalizef();

   // A TWO-COMPONENT dot product.  Both vectors were normalised in
   // three dimensions but only x and y are multiplied, so this is the cosine of the heading error
   // in the horizontal plane, scaled by however much of each vector survived the flattening.
   float loss = fwd.x * want.x + fwd.y * want.y;

   // Clamped at zero from below only; there is no upper clamp, and the
   // fast normalise means dot can exceed 1.0 slightly, which would make `loss` negative and the
   // answer larger than the base.  That is the original behaviour and it is not corrected here.
   const float zero = 0.0f;
   loss = 1.0f - max( loss, zero );

   // base - base * loss * (1 - band), in that association: the original
   // sequence multiplies base by loss first, then by (1 - band), and
   // subtracts the product from base last.
   //
   // So the two penalties are multiplicative, not additive: pointing the right way (loss 0) makes
   // the band irrelevant, and a band of 1.0 makes the heading error irrelevant.  Either one alone
   // being zero returns the base untouched.
   return desiredSpeed
        - desiredSpeed * loss * ( 1.0f - band );
}


//---------------------------------------------------------------------------------------------
// Tank::computeDropPlacement.  The server's per-tick movement
// advance: the Tank's copy of the Herc's computeDropPlacementTimed (ssLocoTerrain.cpp);
// the two are near twins (the same transform publish, forward-speed dot and +-11000 map bound) and
// the Tank's is longer.  Its only caller is maybeUpdateLocomotionAnimation.
//
//   A  while the last ground contact is under 0.2 s old, steer the linear velocity
//                  toward the speed band selectTurnRateBandForAngle answers; a hard landing more than
//                  0.5 s ago also takes the desired-velocity delta (scaled by the definition's
//                  slide) when it points the way the steer does
//   B  set the time slice and the angular velocity, advance the movement
//   C  align the moved transform to the slope, then try it two ways (stepPosition, then
//                  setPosition); neither taking it for two seconds destroys the vehicle
//   D  publish the transform, the one-byte no-op, the forward speed, and the map bound
//---------------------------------------------------------------------------------------------
//@WRITTEN 0x0042f708 Tank::computeDropPlacement
void Tank::computeDropPlacement()
{
   // The manager's clock, read ONCE into a stack slot; both age tests
   // below (and the stamps written at the end) use this copy.
   float now = getManager()->getCurrentTime();

   if( now - contactTime < 0.2f )
   {
      // How far the forward speed is from what the band asks for, per
      // slice, as a body-space +y push turned into world space and scaled by the slice.
      float accel = ( selectTurnRateBandForAngle() - forwardSpeed )
                    / snapshotTimeSlice.lastElapsed;

      Point3F dv;
      Point3F body;
      body.x = 0.0f;
      body.y = accel;
      body.z = 0.0f;
      m_mul( body, RMat3F( transform ), &dv );
      float dt = snapshotTimeSlice.lastElapsed;
      dv.x = dt * dv.x;
      dv.y = dt * dv.y;
      dv.z = dt * dv.z;

      // A hard landing more than 0.5 s ago contributes the desired
      // velocity (desiredSpeed along the body's +y); otherwise the desired velocity is zero.
      Point3F desired;
      if( now - impactTime > 0.5f )
      {
         Point3F want( 0.0f, desiredSpeed, 0.0f );
         m_mul( want, RMat3F( transform ), &desired );
      }
      else
      {
         desired.x = 0.0f;
         desired.y = 0.0f;
         desired.z = 0.0f;
      }

      // The change in the desired velocity since the last tick, and the
      // desired velocity kept for the next one.
      Point3F dDesired = desired;
      dDesired -= lastDesiredVelocity;
      lastDesiredVelocity = desired;

      // Only a change that points the same way as the steer is added,
      // scaled by the definition's slide.
      if( m_dot( dDesired, dv ) > 0.0f )
      {
         float slide = static_cast< TankDefinition * >( vehicleDefinition )->slide;
         dDesired.x = slide * dDesired.x;
         dDesired.y = slide * dDesired.y;
         dDesired.z = slide * dDesired.z;
         dv.x = dDesired.x + dv.x;
         dv.y = dDesired.y + dv.y;
         dv.z = dDesired.z + dv.z;
      }

      // Project the steer off the ground normal (two cross products
      // with groundNormal), keep its length, and take it out of the linear velocity.
      float len = dv.lenf();
      Point3F tmp;
      m_cross( dv, groundNormal, &tmp );
      m_cross( tmp, groundNormal, &dv );
      dv.normalizef();
      dv *= len;

      lVelocity.x -= dv.x;
      lVelocity.y -= dv.y;
      lVelocity.z -= dv.z;
   }

   // B.
   setTimeSlice( snapshotTimeSlice.lastElapsed );
   setAngulerVelocity( Vector3F( 0.0f, 0.0f, yawVelocity ) );

   TMat3F moved;
   updateMovement( &moved );

   // The Tank, unlike the Herc, aligns the moved transform to the slope
   // before trying it.
   computeSlopeAlignedAxis( &moved );

   if( stepPosition( moved, 0.1f, 5.0f ) )
      altVelocity.lastProgressTime = getManager()->getCurrentTime();
   else if( setPosition( moved ) )
      altVelocity.lastProgressTime = getManager()->getCurrentTime();
   else if( getManager()->getCurrentTime() - altVelocity.lastProgressTime > 2.0f )
   {
      esDamageRecord.resetWeaponChargeState( 0, -99999.9f );
      areaRunPartDestructionWalk( 0 );
   }

   // D.  The published transform, then the one-byte no-op.
   publishedTransform = transform;
   onTransformPublished();

   // The forward speed: the transform's row 1 against the linear velocity.
   TMat3F &xf = transform;
   Point3F row1;
   row1.x = xf.m[1][0];
   row1.y = xf.m[1][1];
   row1.z = xf.m[1][2];
   forwardSpeed = m_dot( row1, lVelocity );

   // Out of the +-11000 square: queue a drop-point respawn.
   if( publishedTransform.p.x < -11000.0f || publishedTransform.p.x > 11000.0f ||
       publishedTransform.p.y < -11000.0f || publishedTransform.p.y > 11000.0f )
   {
      dropPointIndex = DropPointInGroup;
      chooseDropPointTransform();
   }
}
