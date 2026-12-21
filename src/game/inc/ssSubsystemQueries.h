#ifndef _SSSUBSYSTEMQUERIES_H_
#define _SSSUBSYSTEMQUERIES_H_

//
// ssSubsystemQueries.h -- the armour record's query value.  It is static and not inline, so every
// file that includes this header carries its own copy whether it calls it or not, as the original
// image does (one per module, at the module's start).
//

#include <ssSubsystemRecords.h>

static float ssArmorQueryValue( const SSArmorSubsystemRecord *armor )
{
   if( armor->component )
      return armor->component->queryValue;
   return 0.0f;
}

#endif
