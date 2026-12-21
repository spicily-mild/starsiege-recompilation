#ifndef _SSTEAMBALANCE_H_
#define _SSTEAMBALANCE_H_

#include <ssServerSettings.h>

//
// Team selection for a joining player.  It deliberately diverges from the original image in one place
// (team representation).
//

class PlayerManager;

Int32 bitMaskToIndex( UInt8 mask );
// chooseTeamForNewPlayer is PlayerManager::chooseTeamForNewPlayer.

// The original code sets the mask through a by-value inline (onAdd's config read, the connect accept): the argument is copied first.
inline void setAllowedTeamMask( UInt8 mask ) { gServerSettings.allowedTeamMask = mask; }

#endif
