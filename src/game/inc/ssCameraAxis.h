#ifndef _SSCAMERAAXIS_H_
#define _SSCAMERAAXIS_H_

//
// ssCameraAxis.h -- the control-axis layout the two free cameras (SimCameraFly, SimCameraEasy) hold six
// of.  Moved out of ssCameraFly.h so both share one definition.
//

#include <types.h>
#include <ssControlAxis.h>

//---------------------------------------------------------------------------------------------
// One control axis of a camera: this tree's TimedTransition (0x74, inc/ssControlAxis.h) and the byte the
// constructor's implicit assignment also copies.  Shared by SimCameraFly (six; axis i: 0
// strafe, 1 forward (and speed), 2 up/down, 3 pitch, 4 roll, 5 yaw, the action ids, onActionEvent
// and SimCameraEasy (six, whose constructor copies axis 0 into the others the
// same way.
//
// Six named members (an array of a class with an assignment would be built by the RTL's
// vector-new helper; the original constructor makes six direct calls to it).
//
// Declared member by member, not as an TimedTransition.  The constructor copies axis 0 into the other
// five with the class's implicit assignment, inlined: the scalars one at a
// time, the 24-byte hold timer as `rep movs`, then the three mode records last, each through an
// inlined record assignment that copies the vector before the flags word.  A plain TimedTransition (an
// array of three records) compiles to a call to the RTL's vector-apply helper instead; this mirror,
// with a user-declared record assignment and three named records, compiles to the original sequence.
// The layout is TimedTransition's, field for field; ctl() hands the object to the axis routines.
class SSCameraAxisMode
{
public:
   Int32 flags;                     // of the record
   float vecX;                      // the vector (three floats: no constructor to run)
   float vecY;
   float vecZ;

   SSCameraAxisMode &operator=( const SSCameraAxisMode &r )
   {
      vecX = r.vecX;
      vecY = r.vecY;
      vecZ = r.vecZ;
      flags = r.flags;
      return *this;
   }
};


#endif
