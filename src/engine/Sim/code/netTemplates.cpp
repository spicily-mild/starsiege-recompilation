//----------------------------------------------------------------------------

//----------------------------------------------------------------------------


//----------------------------------------------------------------------------

#if defined(SS_BORLANDC) && (SS_BORLANDC >= 0x500)

#pragma option -Jg

#include "netGhostManager.h"

template class SortableVector<Net::GhostManager::UpdateQueueEntry>;
template class SortableVector<Net::GhostManager::AddListEntry>;

#endif

