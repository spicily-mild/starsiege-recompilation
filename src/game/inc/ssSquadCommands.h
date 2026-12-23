//---------------------------------------------------------------------------------------------
// ssSquadCommands.h -- the squad command codes, one bit each.
//
// The original command-name table (read by lookupSquadCommandByName) maps the console
// names to these 17 codes.  The same bits are the code of an order event (IssueOrderEvent::code,
// SSObjectEvent::eventCode) and the bits of a vehicle's order word (Vehicle::orderFlags) and, for the
// four a Turret understands, of Turret's own table.
//
// A light header on purpose: it includes nothing, so any unit may take it without changing its object.
//---------------------------------------------------------------------------------------------
#ifndef _SSSQUADCOMMANDS_H_
#define _SSSQUADCOMMANDS_H_

enum
{
   SquadCommandClear          = 0x00000001,
   SquadCommandAttack         = 0x00000002,
   SquadCommandGuard          = 0x00000004,
   SquadCommandFormation      = 0x00000008,
   SquadCommandSpeed          = 0x00000010,
   SquadCommandRetreat        = 0x00000020,
   SquadCommandRotation       = 0x00000040,
   SquadCommandHeight         = 0x00000080,
   SquadCommandFlyThrough     = 0x00000100,
   SquadCommandZigZag         = 0x00000200,
   SquadCommandAcknowledge    = 0x00000400,
   SquadCommandMakeLeader     = 0x04000000,
   SquadCommandHoldFire       = 0x08000000,
   SquadCommandHoldPosition   = 0x10000000,
   SquadCommandCloak          = 0x20000000,
   SquadCommandUseActiveRadar = 0x40000000,
   SquadCommandShutDown       = (int) 0x80000000L
};

#endif
