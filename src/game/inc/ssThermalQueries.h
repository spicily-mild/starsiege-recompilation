#ifndef _SSTHERMALQUERIES_H_
#define _SSTHERMALQUERIES_H_

//
// ssThermalQueries.h -- the thermal diffuser record's state tests (the second half of ssSensorQueries.h).  Static and not
// inline: every file that includes it carries its own copies, called or not.  The thermal module of the original image
// has these two and no ECM pair, so it includes this header alone.
//

#include <ssSubsystemRecords.h>

static bool ssThermalEnabledAndPositive( const SSEnabledRecord *thermal )
{
   return thermal->enabled != 0 && thermal->damageEntry->curHits > 0.0f;
}

static float ssThermalQueryValue( const SSEnabledRecord *thermal )
{
   if( thermal->typeRow )
      return static_cast<const ThermalDiffuserDefinition *>( thermal->typeRow )->queryValue;
   return 0.0f;
}

#endif
