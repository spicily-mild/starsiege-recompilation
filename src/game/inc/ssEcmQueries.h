#ifndef _SSECMQUERIES_H_
#define _SSECMQUERIES_H_

//
// ssEcmQueries.h -- the ECM record's state tests (the first half of ssSensorQueries.h).  Static and not inline: every file
// that includes it carries its own copies, called or not.  The ECM module of the original image has these
// two and no thermal pair, so it includes this header alone.
//

#include <ssSubsystemRecords.h>

// The ECM is working: switched on and its component not destroyed.
static bool ssEcmEnabledAndPositive( const SSEnabledRecord *ecm )
{
   return ecm->enabled != 0 && ecm->damageEntry->curHits > 0.0f;
}

static float ssEcmQueryValue( const SSEnabledRecord *ecm )
{
   if( ecm->typeRow )
      return static_cast<const ECMDefinition *>( ecm->typeRow )->queryValue;
   return 0.0f;
}

#endif
