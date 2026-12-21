#ifndef _SSSENSORQUERIES_H_
#define _SSSENSORQUERIES_H_

//
// ssSensorQueries.h -- the ECM and thermal records' state tests.  Static and not inline: every file
// that includes this header carries its own copies, called or not, as the original modules do
// (in PlayerManager's and the vehicle packer's).
// The ECM and thermal modules of the original image have only their own pair: ssEcmQueries.h, ssThermalQueries.h.
//

#include <ssSubsystemRecords.h>   // not ssSubsystemQueries.h: a module that includes only this header has no armour query in its series
#include <ssEcmQueries.h>
#include <ssThermalQueries.h>

#endif
