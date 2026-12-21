//----------------------------------------------------------------------------

//----------------------------------------------------------------------------


//----------------------------------------------------------------------------

#if defined(SS_BORLANDC) && (SS_BORLANDC >= 0x500)

#pragma option -Jg

#include <simDebris.h>
#include <simExplosion.h>

template class SortableVector<SimDebrisTable::Entry>;
template class SortableVector<SimExplosionTable::Entry>;

#endif


