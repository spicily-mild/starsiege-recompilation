//
// flyerNavigation.h -- the command codes Flyer's handleVehicleCommandCode tests.
#ifndef _SS_FLYER_SLOTS6_H_
#define _SS_FLYER_SLOTS6_H_
class Flyer;

#include <sim.h>
#include <ml.h>

namespace SSFlyerSlots6Layout
{
   // Every code is a single bit.  The names are taken from what each arm does and are not
   // ssAreaDetach.h's SS_OBJEV_* names: that enum is the base handler's reading of the same code
   // space, and the two handlers give the same bit different work.
   enum
   {
      SSFL6CmdSetNavTarget  = 0x00000004,
      SSFL6CmdSetMode       = 0x00000010,
      SSFL6CmdPatrol        = 0x00000020,
      SSFL6CmdSetTwoScalars = 0x00000080,
      SSFL6CmdSetFlag       = 0x00000100,
      SSFL6CmdHoldNav       = 0x10000000,
      SSFL6CmdClearNav      = (Int32) 0x80000000L
   };

   enum
   {
      SSFL6CmdIgnored01     = 0x00000001,
      SSFL6CmdIgnored02     = 0x00000002,
      SSFL6CmdIgnored08     = 0x00000008,
      SSFL6CmdIgnored04M    = 0x04000000,
      SSFL6CmdIgnored08M    = 0x08000000,
      SSFL6CmdIgnored20M    = 0x20000000,
      SSFL6CmdIgnored40M    = 0x40000000
   };
}

#endif // _SS_FLYER_SLOTS6_H_
