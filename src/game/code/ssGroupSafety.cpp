#include <windows.h>
#include "simBase.h"
#include "simGame.h"
#include "console.h"
#include "simMovement.h"
#include "simCollideable.h"
#include <esfObjectTypes.h>
#include <staticBase.h>
#include <ssVehicleClass.h>
#include <ssVehicleDefClasses.h>
#include <ssTeamRelation.h>
#include <simTagDictionary.h>
#include <ssTags.h>
#include <aiTargeting.h>

using namespace SSAiStateNetCloseLayout;

//---------------------------------------------------------------------------------------------
// resolveGroupMaskAndCollectContainers -- original, 244 instructions (the isSafe predicate).  A box of +-radius around
// the centre object is gathered from the world's root container (findObject( 7 )) and every contact is held against
// the team mask the group tag names.  With checkVehicles clear a turret (type 0x800000) that is targetable (0x10000) must not be
// hostile to the mask by its team (an untargetable turret is skipped); every other contact -- and every contact when
// checkVehicles is set -- is a candidate vehicle (type 0x200): not a flyer, not restricted by its definition, and not hostile by its
// team.  Removed contacts are skipped.  False when the world has no root container; otherwise whether every
// contact passed.
// The group tag maps like tagStringToMask above, plus the four mask values themselves; any other tag is the empty mask, which
// teamsHostile never counts as hostile.  The tag, the centre object and checkVehicles arrive in registers, the radius on the stack.
enum { SS_SIM_OBJECT_DELETED_OR_REMOVED = 3 };   // SimObject::Deleted | SimObject::Removed (private enumerators of SimObject)
//@WRITTEN 0x004bf2c8 resolveGroupMaskAndCollectContainers
bool resolveGroupMaskAndCollectContainers( Int32 groupTag, SimObject *center, bool checkVehicles, float radius )
{
   UInt8 mask;
   switch( groupTag )
   {
      case TeamMaskYellow:
      case TeamMaskBlue:
      case TeamMaskRed:
      case TeamMaskPurple:
         mask = (UInt8)groupTag;
         break;
      case IDSTR_TEAM_YELLOW:
         mask = 1;
         break;
      case IDSTR_TEAM_BLUE:
         mask = 2;
         break;
      case IDSTR_TEAM_RED:
         mask = TeamMaskRed;
         break;
      case IDSTR_TEAM_PURPLE:
         mask = TeamMaskPurple;
         break;
      default:
         mask = 0;
         break;
   }

   Point3F position;
   SimMovement *mover = dynamic_cast<SimMovement *>( center );
   if( mover )
      position = mover->transform.p;
   else
   {
      SimObjectTransformQuery transformQuery;
      if( center->processQuery( &transformQuery ) )
         position = transformQuery.tmat.p;
   }

   SimContainer *root = (SimContainer *)center->getManager()->findObject( SimRootContainerId );
   if( !root )
      return false;

   SimContainerList contacts;
   SimContainerQuery query;
   query.id   = center->getId();
   query.type = (UInt32)-1;
   query.mask = SSTargetableObjectType;
   query.box.fMin = position;
   query.box.fMax = position;
   query.box.fMin -= radius;
   query.box.fMax += radius;
   root->findIntersections( query, &contacts );

   bool allClear = true;
   for( Int32 i = 0; allClear && i < contacts.size(); i++ )
   {
      SimContainer *contact = contacts[ i ];
      if( contact->flags.test( SS_SIM_OBJECT_DELETED_OR_REMOVED ) )
         continue;
      if( !checkVehicles && contact->getType().test( StaticShape::TurretTypeMask ) )
      {
         if( !contact->getType().test( SSTargetableObjectType ) )
            continue;
         StaticShape *turret = (StaticShape *)contact;
         allClear &= !teamsHostile( turret->teamMask, mask );
      }
      else if( contact->getType().test( SimVehicleObjectType ) )
      {
         if( contact->getType().test( SS_VEHICLE_TYPE_FLYER ) )
            continue;
         if( ( (Vehicle *)contact )->vehicleDefinition->restricted )
            continue;
         Vehicle *vehicle = (Vehicle *)contact;
         allClear &= !teamsHostile( (UInt8) vehicle->team, mask );
      }
   }
   return allClear;
}

//=============================================================================================
// Vehicle::targetSlotIndex   100 bytes, and 172 with the two callees above
//=============================================================================================
//
// The answer is where this vehicle's own id sits in the tracked target's id vector, and
// inc/ssAiStateNet.h:132 reads the three consumers of that answer as `== 0`, `== 1` and `>= 2`.
//
// The receiver of both helpers is the target, not the vehicle, and the `xchg` is what says so:
//
//
// Read without the xchg it looks like the target's id being sought in the vehicle's vector, which
// is the same question with the two objects swapped and a different answer.  the id field is
// inc/ssAiStateNet.h:87's OffObjectId3C, and that line already records it being read off the
// Target is a different call site, the other way round.
//
// The arm is chosen by the target'S own class flags, bit 0x200 first and bit 0x1000 second, and
// an object with neither falls through to 0.  Both arms reload the target's type word through a register,
// exactly as the other function reloads its own, and the reload is reproduced for the same reason.
//
// A miss and a no-target and a no-arm all return 0, and so does the target that IS at slot 0.
// That collision is original and is visible in the consumer: inc/ssAiStateNet.h:132's OffIn78C is
// set for "slot index == 0", so a vehicle that is not in the target's vector at all feeds the
// belief network the same evidence as one sitting in its first slot.  Recorded, not repaired.
//
Int32 Vehicle::targetSlotIndex()
{
   SimObject *target = trackedTarget;

   if( target == 0 )
      return 0;

   if( target->getType().test( FlagVehicle200 ) )
   {
      const Int32 slot = (
                            (Vehicle *) target )->indexOfIdInTouchList( getId() );
      if( slot != -1 )
         return slot;
   }
   else if( target->getType().test( FlagOther1000 ) )
   {
      const Int32 slot = indexOfIdInTrackedObjects(
                            target, getId() );
      if( slot != -1 )
         return slot;
   }

   return 0;
}
