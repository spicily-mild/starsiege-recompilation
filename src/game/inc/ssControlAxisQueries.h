#ifndef _SSCONTROLAXISQUERIES_H_
#define _SSCONTROLAXISQUERIES_H_

//
// ssControlAxisQueries.h -- two helpers on a control axis.  Static and not inline: every file that
// includes this header carries its own copies, called or not, as the original modules do
// (in PlayerManager's and in the tank's).
//

#include <ssControlAxis.h>

static void ssAxisClearCurrent( TimedTransition *axis )
{
   axis->current = 0.0f;
}

// One servo step, then the axis's present value.
static float ssAxisSample( TimedTransition *axis )
{
   axis->advanceAxisServo();
   return axis->current;
}

#endif
