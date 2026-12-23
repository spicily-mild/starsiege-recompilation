#ifndef _SSPLAYERJOIN_H_
#define _SSPLAYERJOIN_H_

//
// The original join pipeline.  The bodies live in PlayerManager.cpp (the player add,
// PlayerManager::processEvent) and ESCSDelegate.cpp (ESCSDelegate's simConnect / onConnectionRequested /
// onConnectionAccepted).
//
// There is no switch: the rebuild speaks the original handshake only.
//

class PlayerManager;
class SimManager;
struct PlayerRep;

// onPlayerAdd.  Not a member: the original function takes the manager in a register and five
// stack arguments (Borland __fastcall pushes the stack ones left to right, so the declaration order below
// is the reverse of the push order).
void onPlayerAdd( PlayerManager *pm, UInt32 clientId, const char *name, const char *squad, char team,
                  size_t blobLen, void *blob, bool autoDrop );

// handlePlayerVehicleSelect and postPlayerSelectVehicleEvent.
void handlePlayerVehicleSelect( PlayerManager *pm, void *blob, size_t blobLen, long clientId );
void postPlayerSelectVehicleEvent( SimManager *manager, long toId, long clientId, const void *blob, long len );

// The client's mission-start posts (ESCSDelegate::onGhostAlwaysDone calls them).  Each takes the client
// PlayerManager in a register, like onPlayerAdd above.
void postPreloadRequest( PlayerManager *pm );
void postEventToPeerManager( PlayerManager *pm, bool ready );
void reapplySavedDepotVehicle( PlayerManager *pm );

#endif
