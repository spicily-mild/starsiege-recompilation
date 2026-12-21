#ifndef _SSANGLES_H_
#define _SSANGLES_H_

#include <math.h>

//
// ssAngles.h -- angle constants.  Each folds to a constant at compile time:
// SS_DEGREES( 100.0 ) is the float 1.7453293f.
//

#define SS_DEGREES( d )    ( (float) ( (d) * M_PI / 180.0 ) )   // degrees as a float of radians
#define SS_DEG_TO_RAD      ( M_PI / 180.0 )
#define SS_TWO_PI          ( 2.0 * M_PI )                       // the double
#define SS_PI_F            ( (float) M_PI )
#define SS_TWO_PI_F        ( (float) ( 2.0 * M_PI ) )

#endif
