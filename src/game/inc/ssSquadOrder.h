#ifndef _SSSQUADORDER_H_
#define _SSSQUADORDER_H_

class SSAiTaskOwner;

#include <types.h>
#include <simBase.h>
#include <esfObjectTypes.h>
#include <console.h>
#include <m_point.h>
// forward declarations (TF2b)
class CMDConsole;
class SSObjectEvent;


#define SS_EV_SQUAD_ORDER   0x464

class IssueOrderEvent : public SimEvent
{
public:
   UInt8  speak;
   UInt32 code;
   Int32  targetId;
   Int32  argument;
   Int32  argument2;

   // Inline, as the original call sites have it: the base
   // constructors' stores, then the type, then the four derived fields.
   IssueOrderEvent( UInt8 in_speak, UInt32 in_code, Int32 in_targetId )
   {
      type     = SS_EV_SQUAD_ORDER;
      speak    = in_speak;
      code     = in_code;
      targetId = in_targetId;
      argument  = 0;
      argument2 = 0;
   }

   // forEachSelectedObject's builder: type, code and argument only; speak, targetId and argument2 are not stored.
   IssueOrderEvent( UInt32 in_code, Int32 in_argument )
   {
      type = SS_EV_SQUAD_ORDER;
      code = in_code;
      argument  = in_argument;
   }

   // The parseSquadOrder arms build the event with all five derived fields in one expansion.
   IssueOrderEvent( UInt8 in_speak, UInt32 in_code, Int32 in_targetId, Int32 in_argument, Int32 in_argument2 )
   {
      type     = SS_EV_SQUAD_ORDER;
      speak    = in_speak;
      code     = in_code;
      targetId = in_targetId;
      argument  = in_argument;
      argument2 = in_argument2;
   }
};


// An inline, as the arms expand it at every site: the event is built in the arm's own frame and
// posted through its virtual. The parameter order is (speak, to, ...), the order bcc32 evaluates inline
// parameters in, and the event's five derived fields are stored once, in one expansion.
static inline void ssPostSquadOrder( UInt8 speak, SimObject *to, UInt32 code, Int32 targetId,
                              Int32 argument, Int32 argument2 )
{
   IssueOrderEvent ev( speak, code, targetId, argument, argument2 );
   to->processEvent( &ev );
}

#define SS_SQUAD_CMD_ATTACK   0x2

// Looks a command up by name in the table of seventeen { name, code } rows (stricmp); -1 on a miss.
Int32 lookupSquadCommandByName( const char *name );

// Vehicle::Order and its subclasses: inc/ssVehicleOrder.h.
class Vehicle;
Int32 getAttachmentTargetId( SimObject *target );

// handleObjectEventWithChatter's code-2 arm.  Declared in inc/ssAreaDetach.h; defined here.
// Vehicle::processEvent's 0x464 arm, defined in ssAreaDetach.cpp -- a phantom module in the
// pinned image, so SSHercObject::processEvent declines the 0x464 event instead of calling this (12B
// correction).  Declared for reference only; same signature as
// inc/ssAreaDetach.h.

// The task controller half: these two signatures are the ones applyTaskCommandEvent declares extern and
// calls; the definitions are here so both callers bind to one body. `tag` is stored as a dword (the Attack
// execute passes the vehicle's id); the orbit angle, bias and clock-plus-bias land in the controller's own
// fields (the member SSAiTaskOwner::setOrbitTarget is declared in ssOnAddInit.h).

//---------------------------------------------------------------------------------------------
// The formation table, built by the original
// newFormation console arm.
// One 0xc0-byte record per call: the name, ten slot points {x, y, 0}, and
// ten headings in radians.  scripts.vol defines Att0..Att8, which the Attack execute looks up.
//---------------------------------------------------------------------------------------------
struct FormationDefinition
{
   char   name[ 32 ];
   Point3F point[ 10 ];
   float  heading[ 10 ];
};
typedef Vector<FormationDefinition> SSFormationTable;   // gSSFormations, ssSquadCommand.cpp


// The console surface: gameConsoleCallback's squad-order arm calls parseSquadOrder (see the .cpp), and
// ssRegisterSquadOrderCommands is the registerVehicleConsoleCommands row that names it.
void  parseSquadOrder( CMDConsole *console, int argc, const char *argv[], bool squadMate );

#endif
